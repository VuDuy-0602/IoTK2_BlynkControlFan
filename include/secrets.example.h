/**
 * @file    secrets.example.h
 * @brief   Mẫu cấu hình thông tin kết nối (WiFi, Blynk IoT, Google Apps Script).
 * @note    Sao chép file này thành `include/secrets.h` và điền thông tin thật của bạn.
 *          File `include/secrets.h` đã được thêm vào `.gitignore` để không bị lộ lên Git.
 */

#ifndef SECRETS_H
#define SECRETS_H

// --- Thông tin WiFi ---
#define WIFI_SSID           "TTTN-KTNL-CGCN"
#define WIFI_PASSWORD       "@ttktnl0000"

// --- Thông tin Blynk IoT (lấy từ Blynk Console -> Device Info) ---
#define BLYNK_TEMPLATE_ID "TMPL6o-anSJgG"
#define BLYNK_TEMPLATE_NAME "ControlFan"
#define BLYNK_AUTH_TOKEN "5DmZ3XYWSRBy9LSq3rfK1w8OdQZtMFRb"

// --- URL Web App Google Apps Script đồng bộ Google Calendar ---
// Để chuỗi rỗng "" nếu chưa triển khai Google Calendar
#define GOOGLE_SCRIPT_URL   ""

#endif // SECRETS_H
