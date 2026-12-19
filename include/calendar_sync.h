/**
 * @file    calendar_sync.h
 * @brief   Đồng bộ lịch trình từ Google Calendar thông qua Google Apps Script Web App.
 * @note    Sử dụng FreeRTOS Task chạy trên Core 0 cho yêu cầu HTTPS để đảm bảo loop()
 *          (nút nhấn, relay interlock, OLED, Blynk) hoàn toàn không bị chặn (non-blocking).
 */

#ifndef CALENDAR_SYNC_H
#define CALENDAR_SYNC_H

#include <Arduino.h>

// Khởi tạo mutex và FreeRTOS task đồng bộ lịch trình
void calendarSyncInit();

// Gọi liên tục trong loop(): kích đồng bộ theo chu kỳ và áp dụng kết quả mới
void calendarSyncUpdate(bool wifiConnected);

// Thông báo khi người dùng thao tác tay (nút nhấn/Blynk) để không tự bật lại cùng sự kiện
void calendarSyncNotifyManualOverride();

// Trạng thái sự kiện lịch trình hiện tại (phục vụ hiển thị OLED & Blynk)
bool calendarIsScheduleActive();
const char* calendarGetActiveTitle();

#endif // CALENDAR_SYNC_H
