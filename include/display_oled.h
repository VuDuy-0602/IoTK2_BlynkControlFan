/**
 * @file    display_oled.h
 * @brief   Hiển thị thông tin quạt lên màn hình OLED 0.96" I2C (SSD1306 128x64).
 */

#ifndef DISPLAY_OLED_H
#define DISPLAY_OLED_H

#include <Arduino.h>
#include "fan_control.h"

// Dữ liệu tổng hợp để hiển thị trên màn hình OLED
struct DisplayData {
    float       tempC;
    bool        tempValid;
    FanState    fan;
    bool        wifiConnected;
    bool        blynkConnected;
    bool        scheduleActive;
    const char* scheduleTitle;
};

// Khởi tạo giao tiếp I2C và màn hình OLED SSD1306
void displayOledInit();

// Cập nhật màn hình OLED theo chu kỳ hoặc ngay khi forceRefresh = true (non-blocking)
void displayOledUpdate(const DisplayData& data, bool forceRefresh = false);

#endif // DISPLAY_OLED_H
