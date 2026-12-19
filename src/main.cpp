/**
 * ============================================================================
 * @file    main.cpp
 * @brief   Hệ thống Quạt Điện Dân Dụng Thông Minh (ESP32 + Blynk IoT + Google Calendar)
 * @board   ESP32 DOIT DevKit V1
 * @note    Kiến trúc modular, 100% Non-Blocking (không dùng delay trong loop),
 *          tích hợp khóa liên động relay an toàn và thứ tự ưu tiên điều khiển.
 * ============================================================================
 */

#include <Arduino.h>

#include "config.h"
#include "fan_control.h"
#include "button_handler.h"
#include "temp_sensor.h"
#include "display_oled.h"
#include "blynk_handler.h"
#include "calendar_sync.h"

namespace {

// Xử lý 5 nút nhấn vật lý (ưu tiên cao nhất trong toàn hệ thống)
void handlePhysicalButtons() {
    if (buttonWasPressed(ButtonId::POWER)) {
        Serial.println(F("[BTN] Nhan nut NGUON"));
        fanTogglePower(ControlSource::PHYSICAL_BUTTON);
    }

    if (buttonWasPressed(ButtonId::SPEED_1)) {
        Serial.println(F("[BTN] Nhan nut TOC DO 1"));
        fanSetSpeed(FanSpeed::SPEED_1, ControlSource::PHYSICAL_BUTTON);
    }

    if (buttonWasPressed(ButtonId::SPEED_2)) {
        Serial.println(F("[BTN] Nhan nut TOC DO 2"));
        fanSetSpeed(FanSpeed::SPEED_2, ControlSource::PHYSICAL_BUTTON);
    }

    if (buttonWasPressed(ButtonId::SPEED_3)) {
        Serial.println(F("[BTN] Nhan nut TOC DO 3"));
        fanSetSpeed(FanSpeed::SPEED_3, ControlSource::PHYSICAL_BUTTON);
    }

    if (buttonWasPressed(ButtonId::OSC)) {
        Serial.println(F("[BTN] Nhan nut DAO GIO"));
        fanToggleOscillation(ControlSource::PHYSICAL_BUTTON);
    }
}

}  // namespace

void setup() {
    Serial.begin(115200);
    Serial.println();
    Serial.println(F("=================================================="));
    Serial.println(F("   QUAT DIEN THONG MINH - ESP32 + BLYNK + CAL     "));
    Serial.println(F("=================================================="));

    // 1. Khởi tạo Relay ĐẦU TIÊN ở mức LOW để đảm bảo an toàn điện ngay lúc cấp nguồn
    fanControlInit();

    // 2. Khởi tạo các ngoại vi phần cứng
    buttonHandlerInit();
    tempSensorInit();
    displayOledInit();

    // 3. Khởi tạo kết nối mạng, Blynk IoT và đồng bộ Google Calendar (non-blocking)
    blynkHandlerInit();
    calendarSyncInit();
}

void loop() {
    bool forceOledRefresh = false;

    // 1. Quét và xử lý 5 nút nhấn vật lý (ưu tiên cao nhất, phản hồi tức thì)
    buttonHandlerUpdate();
    handlePhysicalButtons();

    // 2. Cập nhật máy trạng thái khóa liên động Relay (dead-time 80ms không chặn)
    fanControlUpdate();

    // 3. Đọc cảm biến nhiệt độ DS18B20 theo chu kỳ (không chặn)
    tempSensorUpdate();
    if (tempSensorConsumeNewReading()) {
        fanEvaluateTemperature(tempSensorGetCelsius(), tempSensorIsValid());
        forceOledRefresh = true;
    }

    // 4. Duy trì kết nối WiFi/Blynk và xử lý lệnh điều khiển từ xa
    blynkHandlerUpdate(tempSensorGetCelsius(), tempSensorIsValid());

    // 5. Đồng bộ lịch trình Google Calendar (chạy HTTPS trên Core 0)
    calendarSyncUpdate(blynkIsWifiConnected());

    // 6. Ghi nhận thao tác tay để khóa tự động bật lại cho sự kiện lịch trình hiện tại
    if (fanConsumeManualOverride()) {
        calendarSyncNotifyManualOverride();
    }

    // 7. Khi trạng thái quạt thay đổi -> đánh giá lại Auto (nếu vừa bật) & đồng bộ ngược lên Blynk
    if (fanConsumeStateChanged()) {
        fanEvaluateTemperature(tempSensorGetCelsius(), tempSensorIsValid());
        blynkSyncFanState(fanGetState(), calendarGetActiveTitle());
        forceOledRefresh = true;
    }

    // 8. Cập nhật màn hình OLED 0.96 inch
    DisplayData oledData;
    oledData.tempC          = tempSensorGetCelsius();
    oledData.tempValid      = tempSensorIsValid();
    oledData.fan            = fanGetState();
    oledData.wifiConnected  = blynkIsWifiConnected();
    oledData.blynkConnected = blynkIsConnected();
    oledData.scheduleActive = calendarIsScheduleActive();
    oledData.scheduleTitle  = calendarGetActiveTitle();

    displayOledUpdate(oledData, forceOledRefresh);
}
