/**
 * @file    blynk_handler.h
 * @brief   Quản lý kết nối WiFi + Blynk IoT (non-blocking), nhận lệnh điều khiển
 *          và đồng bộ trạng thái 2 chiều với ứng dụng Blynk.
 */

#ifndef BLYNK_HANDLER_H
#define BLYNK_HANDLER_H

#include <Arduino.h>
#include "fan_control.h"

// Khởi tạo WiFi ở chế độ Station và cấu hình Blynk IoT (không chặn)
void blynkHandlerInit();

// Duy trì kết nối WiFi/Blynk và xử lý các gói tin đến (gọi liên tục trong loop)
void blynkHandlerUpdate(float tempC, bool tempValid);

// Đồng bộ trạng thái quạt hiện tại ngược lên ứng dụng Blynk
void blynkSyncFanState(const FanState& state, const char* scheduleTitle);

// Trạng thái kết nối hiện tại (phục vụ hiển thị OLED và đồng bộ Calendar)
bool blynkIsWifiConnected();
bool blynkIsConnected();

#endif // BLYNK_HANDLER_H
