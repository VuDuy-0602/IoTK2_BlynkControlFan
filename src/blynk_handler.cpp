/**
 * @file    blynk_handler.cpp
 * @brief   Triển khai kết nối WiFi/Blynk IoT non-blocking và đồng bộ trạng thái 2 chiều.
 */

#include "secrets.h"
#include "config.h"
#include "blynk_handler.h"

// Bật log Blynk ra Serial (có thể comment dòng này nếu muốn tắt log chi tiết)
#define BLYNK_PRINT Serial

#include <WiFi.h>
#include <WiFiClient.h>
#include <BlynkSimpleEsp32.h>

namespace {

unsigned long gLastWifiRetryMs  = 0;
unsigned long gLastBlynkRetryMs = 0;
unsigned long gLastTempPushMs   = 0;
bool          gBlynkConfigured  = false;
bool          gLastWifiStatus   = false;
bool          gLastBlynkStatus  = false;
bool          gPendingFullSync  = false;

// Kiểm tra thông tin WiFi / Blynk có phải giá trị thật (không phải chuỗi placeholder)
bool isValidCredential(const char* value, const char* placeholder) {
    return (value != nullptr && value[0] != '\0' && strcmp(value, placeholder) != 0);
}

// Đẩy ngưỡng nhiệt độ Auto hiện tại lên Blynk
void pushAutoThresholdsToBlynk() {
    if (!Blynk.connected()) {
        return;
    }
    AutoTempThresholds th = fanGetAutoThresholds();
    Blynk.virtualWrite(VPIN_TEMP_LOW, th.low);
    Blynk.virtualWrite(VPIN_TEMP_MED, th.med);
    Blynk.virtualWrite(VPIN_TEMP_HIGH, th.high);
}

}  // namespace

// ============================================================================
// CÁC CALLBACK NHẬN LỆNH TỪ ỨNG DỤNG BLYNK IOT
// ============================================================================

// Khi kết nối lại với máy chủ Blynk -> đánh dấu cần đồng bộ trạng thái lên App
BLYNK_CONNECTED() {
    Serial.println(F("[BLYNK] Da ket noi may chu Blynk IoT"));
    // Lấy lại cấu hình ngưỡng nhiệt độ người dùng đã đặt trên App (nếu có)
    Blynk.syncVirtual(VPIN_TEMP_LOW, VPIN_TEMP_MED, VPIN_TEMP_HIGH);
    gPendingFullSync = true;
}

// V0: Công tắc nguồn chính
BLYNK_WRITE(VPIN_POWER) {
    bool powerOn = (param.asInt() != 0);
    Serial.printf("[BLYNK] Nhan lenh NGUON: %s\n", powerOn ? "BAT" : "TAT");
    fanSetPower(powerOn, ControlSource::BLYNK_APP);
}

// V1: Chọn tốc độ gió (0 = Tắt, 1..3 = Số 1..3)
BLYNK_WRITE(VPIN_SPEED) {
    int rawSpeed = constrain(param.asInt(), 0, 3);
    Serial.printf("[BLYNK] Nhan lenh TOC DO: %d\n", rawSpeed);
    fanSetSpeed(static_cast<FanSpeed>(rawSpeed), ControlSource::BLYNK_APP);
}

// V2: Bật/tắt đảo gió (quay 2 bên)
BLYNK_WRITE(VPIN_OSC) {
    bool oscOn = (param.asInt() != 0);
    Serial.printf("[BLYNK] Nhan lenh DAO GIO: %s\n", oscOn ? "BAT" : "TAT");
    fanSetOscillation(oscOn, ControlSource::BLYNK_APP);
}

// V3: Bật/tắt chế độ Auto theo nhiệt độ (chỉ cho phép bật/tắt qua Blynk)
BLYNK_WRITE(VPIN_AUTO_MODE) {
    bool autoEnable = (param.asInt() != 0);
    Serial.printf("[BLYNK] Nhan lenh che do AUTO: %s\n", autoEnable ? "BAT" : "TAT");
    fanSetAutoMode(autoEnable, ControlSource::BLYNK_APP);
}

// V6: Ngưỡng nhiệt độ tắt quạt / bật số 1
BLYNK_WRITE(VPIN_TEMP_LOW) {
    float newLow          = param.asFloat();
    AutoTempThresholds th = fanGetAutoThresholds();
    fanSetAutoThresholds(newLow, th.med, th.high);
}

// V7: Ngưỡng nhiệt độ chuyển số 2
BLYNK_WRITE(VPIN_TEMP_MED) {
    float newMed          = param.asFloat();
    AutoTempThresholds th = fanGetAutoThresholds();
    fanSetAutoThresholds(th.low, newMed, th.high);
}

// V8: Ngưỡng nhiệt độ chuyển số 3
BLYNK_WRITE(VPIN_TEMP_HIGH) {
    float newHigh         = param.asFloat();
    AutoTempThresholds th = fanGetAutoThresholds();
    fanSetAutoThresholds(th.low, th.med, newHigh);
}

// ============================================================================
// HÀM GIAO DIỆN MODULE
// ============================================================================

void blynkHandlerInit() {
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);

    if (isValidCredential(WIFI_SSID, "TEN_WIFI_CUA_BAN")) {
        WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
        Serial.printf("[WIFI] Dang ket noi toi mang: %s\n", WIFI_SSID);
    } else {
        Serial.println(F("[WIFI] Chua cau hinh WIFI_SSID trong include/secrets.h (chay che do Offline)"));
    }

    if (isValidCredential(BLYNK_AUTH_TOKEN, "YOUR_BLYNK_AUTH_TOKEN")) {
        Blynk.config(BLYNK_AUTH_TOKEN);
        gBlynkConfigured = true;
        Serial.println(F("[BLYNK] Da nap cau hinh token (ket noi non-blocking)"));
    } else {
        gBlynkConfigured = false;
        Serial.println(F("[BLYNK] Chua cau hinh BLYNK_AUTH_TOKEN trong include/secrets.h"));
    }

    gLastWifiRetryMs  = millis();
    gLastBlynkRetryMs = millis();
    gLastTempPushMs   = millis();
}

void blynkHandlerUpdate(float tempC, bool tempValid) {
    const unsigned long now = millis();
    const bool wifiNow      = (WiFi.status() == WL_CONNECTED);

    // Log chuyển trạng thái kết nối WiFi
    if (wifiNow != gLastWifiStatus) {
        gLastWifiStatus = wifiNow;
        if (wifiNow) {
            Serial.printf("[WIFI] Da ket noi! IP: %s\n", WiFi.localIP().toString().c_str());
        } else {
            Serial.println(F("[WIFI] Mat ket noi WiFi (nut nhan vat ly van hoat dong binh thuong)"));
        }
    }

    // Tự động thử kết nối lại WiFi theo chu kỳ nếu bị rớt
    if (!wifiNow) {
        if (isValidCredential(WIFI_SSID, "TEN_WIFI_CUA_BAN") &&
            (now - gLastWifiRetryMs) >= WIFI_RECONNECT_INTERVAL_MS) {
            gLastWifiRetryMs = now;
            WiFi.reconnect();
        }
        gLastBlynkStatus = false;
        return;
    }

    if (!gBlynkConfigured) {
        return;
    }

    // Duy trì hoặc thử kết nối lại Blynk không làm treo hệ thống
    if (Blynk.connected()) {
        Blynk.run();
    } else if ((now - gLastBlynkRetryMs) >= BLYNK_RECONNECT_INTERVAL_MS) {
        gLastBlynkRetryMs = now;
        Blynk.connect(1000);  // Giới hạn thời gian chờ tối đa 1s để không đơ nút nhấn
    }

    const bool blynkNow = Blynk.connected();
    if (blynkNow != gLastBlynkStatus) {
        gLastBlynkStatus = blynkNow;
        if (!blynkNow) {
            Serial.println(F("[BLYNK] Mat ket noi may chu Blynk"));
        }
    }

    if (!blynkNow) {
        return;
    }

    // Đồng bộ toàn bộ trạng thái ngay khi vừa kết nối thành công
    if (gPendingFullSync) {
        gPendingFullSync = false;
        blynkSyncFanState(fanGetState(), "");
        pushAutoThresholdsToBlynk();
    }

    // Đẩy dữ liệu nhiệt độ lên Blynk định kỳ
    if (tempValid && (now - gLastTempPushMs) >= BLYNK_TEMP_PUSH_INTERVAL_MS) {
        gLastTempPushMs = now;
        Blynk.virtualWrite(VPIN_TEMPERATURE, tempC);
    }
}

void blynkSyncFanState(const FanState& state, const char* scheduleTitle) {
    if (!Blynk.connected()) {
        return;
    }

    const uint8_t reportedSpeed = state.power ? static_cast<uint8_t>(state.targetSpeed) : 0;
    const bool    reportedOsc   = state.power && state.oscillation;
    const bool    isAuto        = (state.mode == ControlMode::AUTO);

    Blynk.virtualWrite(VPIN_POWER, state.power ? 1 : 0);
    Blynk.virtualWrite(VPIN_SPEED, reportedSpeed);
    Blynk.virtualWrite(VPIN_OSC, reportedOsc ? 1 : 0);
    Blynk.virtualWrite(VPIN_AUTO_MODE, isAuto ? 1 : 0);

    // Chuỗi mô tả trạng thái chi tiết hiển thị trên Widget Label (V5)
    char statusBuf[64];
    if (state.mode == ControlMode::SCHEDULE && scheduleTitle != nullptr && scheduleTitle[0] != '\0') {
        snprintf(statusBuf, sizeof(statusBuf), "LICH: %s (S%u)", scheduleTitle, reportedSpeed);
    } else if (state.mode == ControlMode::AUTO) {
        snprintf(statusBuf, sizeof(statusBuf), "AUTO | %s",
                 state.power ? (reportedSpeed == 1 ? "SO 1" : (reportedSpeed == 2 ? "SO 2" : "SO 3")) : "TAT");
    } else {
        snprintf(statusBuf, sizeof(statusBuf), "MANUAL | %s",
                 state.power ? (reportedSpeed == 1 ? "SO 1" : (reportedSpeed == 2 ? "SO 2" : "SO 3")) : "TAT");
    }
    Blynk.virtualWrite(VPIN_STATUS_TEXT, statusBuf);
}

bool blynkIsWifiConnected() {
    return (WiFi.status() == WL_CONNECTED);
}

bool blynkIsConnected() {
    return gBlynkConfigured && Blynk.connected();
}
