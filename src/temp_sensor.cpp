/**
 * @file    temp_sensor.cpp
 * @brief   Triển khai đọc cảm biến DS18B20 non-blocking bằng setWaitForConversion(false).
 */

#include "temp_sensor.h"
#include "config.h"

#include <OneWire.h>
#include <DallasTemperature.h>

namespace {

OneWire           gOneWire(PIN_DS18B20);
DallasTemperature gSensors(&gOneWire);

float         gCurrentTempC        = 0.0f;
bool          gTempValid           = false;
bool          gNewReadingAvailable = false;
bool          gConversionPending   = false;
bool          gFirstReadDone       = false;
unsigned long gLastRequestMs       = 0;

}  // namespace

void tempSensorInit() {
    gSensors.begin();
    gSensors.setResolution(12);
    // QUAN TRỌNG: Tắt chế độ chờ đồng bộ để không chặn loop() 750ms
    gSensors.setWaitForConversion(false);

    // Gửi yêu cầu chuyển đổi đầu tiên ngay khi khởi động
    gSensors.requestTemperatures();
    gLastRequestMs     = millis();
    gConversionPending = true;

    Serial.printf("[TEMP] Khoi tao DS18B20 (so cam bien phat hien: %u)\n", gSensors.getDeviceCount());
}

void tempSensorUpdate() {
    const unsigned long now = millis();

    // Bước 1: Đang chờ cảm biến chuyển đổi xong (~750ms với 12-bit)
    if (gConversionPending) {
        if ((now - gLastRequestMs) >= TEMP_CONVERSION_WAIT_MS) {
            float reading      = gSensors.getTempCByIndex(0);
            gConversionPending = false;

            // Bỏ qua giá trị lỗi -127°C hoặc giá trị reset 85°C ở lần đọc đầu tiên
            bool isPowerOnResetValue = (!gFirstReadDone && fabsf(reading - 85.0f) < 0.01f);
            bool isOutOfRange        = (reading == DEVICE_DISCONNECTED_C || reading < -55.0f || reading > 125.0f);

            gFirstReadDone = true;

            if (!isOutOfRange && !isPowerOnResetValue) {
                gCurrentTempC        = reading;
                gTempValid           = true;
                gNewReadingAvailable = true;
            } else {
                gTempValid = false;
            }
        }
        return;
    }

    // Bước 2: Chờ đủ chu kỳ rồi mới yêu cầu phép đo tiếp theo
    if ((now - gLastRequestMs) >= TEMP_READ_INTERVAL_MS) {
        gSensors.requestTemperatures();
        gLastRequestMs     = now;
        gConversionPending = true;
    }
}

float tempSensorGetCelsius() {
    return gCurrentTempC;
}

bool tempSensorIsValid() {
    return gTempValid;
}

bool tempSensorConsumeNewReading() {
    bool ready           = gNewReadingAvailable;
    gNewReadingAvailable = false;
    return ready;
}
