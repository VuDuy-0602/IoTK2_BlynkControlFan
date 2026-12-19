/**
 * @file    calendar_sync.cpp
 * @brief   Triển khai HTTP GET tới Google Apps Script trên Core 0 (Non-Blocking)
 *          và cơ chế tôn trọng thao tác tay cho cùng sự kiện Google Calendar.
 */

#include "calendar_sync.h"
#include "config.h"
#include "secrets.h"
#include "fan_control.h"

#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>

namespace {

// Kết quả phân tích JSON trả về từ Google Apps Script
struct CalendarPollResult {
    bool     valid;
    bool     active;
    bool     useAutoMode;
    FanSpeed speed;
    bool     osc;
    char     eventId[64];
    char     title[40];
};

TaskHandle_t      gCalendarTaskHandle  = nullptr;
SemaphoreHandle_t gResultMutex         = nullptr;

CalendarPollResult gSharedResult       = {};
volatile bool      gHasPendingResult   = false;
volatile bool      gFetchInProgress    = false;

unsigned long      gLastTriggerMs      = 0;
bool               gFirstSyncDone      = false;
bool               gUrlConfigured      = false;

// Trạng thái theo dõi sự kiện trên Core 1
char gActiveEventId[64]     = "";
char gOverriddenEventId[64] = "";
char gActiveTitle[40]       = "";
bool gScheduleRunning       = false;

bool isValidScriptUrl(const char* url) {
    if (url == nullptr || url[0] == '\0') {
        return false;
    }
    if (strstr(url, "YOUR_DEPLOYMENT_ID") != nullptr) {
        return false;
    }
    return (strncmp(url, "https://", 8) == 0 || strncmp(url, "http://", 7) == 0);
}

// Thực hiện HTTPS GET tới Google Apps Script và phân tích JSON (chạy trên Core 0)
bool fetchScheduleFromGoogle(CalendarPollResult& out) {
    memset(&out, 0, sizeof(out));

    WiFiClientSecure client;
    client.setInsecure();  // Chấp nhận chứng chỉ Google Apps Script mà không cần cập nhật root CA thủ công

    HTTPClient http;
    http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);  // Apps Script luôn trả về 302 Redirect
    http.setTimeout(CALENDAR_HTTP_TIMEOUT_MS);

    if (!http.begin(client, GOOGLE_SCRIPT_URL)) {
        Serial.println(F("[CAL] Loi khoi tao ket noi HTTP toi Google Apps Script"));
        return false;
    }

    int httpCode = http.GET();
    if (httpCode != HTTP_CODE_OK) {
        Serial.printf("[CAL] HTTP GET that bai, ma loi: %d\n", httpCode);
        http.end();
        return false;
    }

    String payload = http.getString();
    http.end();

    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, payload);
    if (err) {
        Serial.printf("[CAL] Loi phan tich JSON: %s\n", err.c_str());
        return false;
    }

    out.valid  = true;
    out.active = doc["active"] | false;

    const char* idStr    = doc["eventId"] | "";
    const char* titleStr = doc["title"] | "";
    const char* modeStr  = doc["mode"] | "MANUAL";
    int         spdVal   = doc["speed"] | 1;
    out.osc              = doc["osc"] | false;

    strncpy(out.eventId, idStr, sizeof(out.eventId) - 1);
    strncpy(out.title, titleStr, sizeof(out.title) - 1);

    out.useAutoMode = (strcasecmp(modeStr, "AUTO") == 0);
    spdVal          = constrain(spdVal, 0, 3);
    out.speed       = static_cast<FanSpeed>(spdVal);

    return true;
}

// Task FreeRTOS chạy riêng trên Core 0 để không gây nghẽn loop() ở Core 1
void calendarFetchTask(void* param) {
    (void)param;
    for (;;) {
        // Ngủ hoàn toàn (0% CPU) cho tới khi nhận tín hiệu kích hoạt từ loop()
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);

        gFetchInProgress = true;
        CalendarPollResult localResult;

        if (WiFi.status() == WL_CONNECTED && fetchScheduleFromGoogle(localResult)) {
            if (xSemaphoreTake(gResultMutex, pdMS_TO_TICKS(200)) == pdTRUE) {
                gSharedResult     = localResult;
                gHasPendingResult = true;
                xSemaphoreGive(gResultMutex);
            }
        }

        gFetchInProgress = false;
    }
}

// Xử lý kết quả đồng bộ trên Core 1 theo đúng thứ tự ưu tiên mục 5.3
void applyPollResult(const CalendarPollResult& res) {
    if (!res.valid) {
        return;
    }

    if (res.active) {
        // Nếu người dùng đã thao tác tay trong khung giờ của chính sự kiện này -> tôn trọng thao tác tay
        if (gOverriddenEventId[0] != '\0' && strcmp(res.eventId, gOverriddenEventId) == 0) {
            return;
        }

        // Chỉ kích hoạt khi phát hiện sự kiện mới (hoặc sự kiện lần đầu bắt đầu)
        if (!gScheduleRunning || strcmp(res.eventId, gActiveEventId) != 0) {
            strncpy(gActiveEventId, res.eventId, sizeof(gActiveEventId) - 1);
            gActiveEventId[sizeof(gActiveEventId) - 1] = '\0';

            strncpy(gActiveTitle, res.title, sizeof(gActiveTitle) - 1);
            gActiveTitle[sizeof(gActiveTitle) - 1] = '\0';

            gScheduleRunning = true;

            Serial.printf("[CAL] Bat dau su kien: \"%s\" (mode=%s, speed=%u, osc=%d)\n",
                          gActiveTitle,
                          res.useAutoMode ? "AUTO" : "MANUAL",
                          static_cast<uint8_t>(res.speed),
                          res.osc ? 1 : 0);

            fanApplySchedule(true, res.useAutoMode, res.speed, res.osc);
        }
    } else {
        // Không còn sự kiện nào đang diễn ra trên Google Calendar
        if (gScheduleRunning) {
            bool wasOverridden = (gOverriddenEventId[0] != '\0' &&
                                  strcmp(gActiveEventId, gOverriddenEventId) == 0);
            if (!wasOverridden) {
                fanApplySchedule(false, false, FanSpeed::OFF, false);
            }
        }

        // Đặt lại trạng thái để sẵn sàng cho khung giờ kế tiếp
        gScheduleRunning      = false;
        gActiveEventId[0]     = '\0';
        gOverriddenEventId[0] = '\0';
        gActiveTitle[0]       = '\0';
    }
}

}  // namespace

void calendarSyncInit() {
    gUrlConfigured = isValidScriptUrl(GOOGLE_SCRIPT_URL);
    if (!gUrlConfigured) {
        Serial.println(F("[CAL] Chua cau hinh GOOGLE_SCRIPT_URL trong include/secrets.h (tam tat dong bo lich)"));
        return;
    }

    gResultMutex = xSemaphoreCreateMutex();
    if (gResultMutex == nullptr) {
        Serial.println(F("[CAL] Loi tao Mutex cho Calendar Sync"));
        gUrlConfigured = false;
        return;
    }

    // Tạo task trên Core 0 với stack 8192 bytes đủ an toàn cho TLS/HTTPS
    BaseType_t ok = xTaskCreatePinnedToCore(
        calendarFetchTask,
        "CalendarSyncTask",
        8192,
        nullptr,
        1,
        &gCalendarTaskHandle,
        0);

    if (ok != pdPASS) {
        Serial.println(F("[CAL] Loi tao FreeRTOS Task cho Calendar Sync"));
        gUrlConfigured = false;
        return;
    }

    gLastTriggerMs = millis();
    gFirstSyncDone = false;
    Serial.println(F("[CAL] Khoi tao dong bo Google Calendar (Non-Blocking Core 0) thanh cong"));
}

void calendarSyncUpdate(bool wifiConnected) {
    if (!gUrlConfigured) {
        return;
    }

    // 1. Lấy kết quả mới từ Core 0 nếu có (không chặn)
    if (gHasPendingResult) {
        CalendarPollResult resultCopy;
        bool               gotData = false;

        if (xSemaphoreTake(gResultMutex, 0) == pdTRUE) {
            resultCopy        = gSharedResult;
            gHasPendingResult = false;
            gotData           = true;
            xSemaphoreGive(gResultMutex);
        }

        if (gotData) {
            applyPollResult(resultCopy);
        }
    }

    // 2. Kích hoạt task gọi HTTP GET theo chu kỳ khi WiFi đã sẵn sàng
    if (!wifiConnected || gFetchInProgress || gCalendarTaskHandle == nullptr) {
        return;
    }

    const unsigned long now      = millis();
    const unsigned long interval = gFirstSyncDone ? CALENDAR_SYNC_INTERVAL_MS : CALENDAR_INITIAL_DELAY_MS;

    if ((now - gLastTriggerMs) >= interval) {
        gLastTriggerMs = now;
        gFirstSyncDone = true;
        xTaskNotifyGive(gCalendarTaskHandle);
    }
}

void calendarSyncNotifyManualOverride() {
    if (gScheduleRunning && gActiveEventId[0] != '\0') {
        strncpy(gOverriddenEventId, gActiveEventId, sizeof(gOverriddenEventId) - 1);
        gOverriddenEventId[sizeof(gOverriddenEventId) - 1] = '\0';
        gScheduleRunning = false;
        Serial.printf("[CAL] Ghi nhan thao tac tay -> Bo qua tu dong bat lai cho su kien: %s\n",
                      gOverriddenEventId);
    }
}

bool calendarIsScheduleActive() {
    return gScheduleRunning;
}

const char* calendarGetActiveTitle() {
    return gActiveTitle;
}
