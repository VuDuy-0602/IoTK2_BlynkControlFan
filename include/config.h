/**
 * @file    config.h
 * @brief   Cấu hình phần cứng (GPIO), hằng số thời gian, ngưỡng nhiệt độ và Virtual Pins Blynk.
 * @note    Tuân thủ quy tắc chọn chân an toàn cho ESP32 DOIT DevKit V1:
 *          - Không dùng GPIO 34, 35, 36, 39 (chỉ nhận tín hiệu, không có INPUT_PULLUP nội).
 *          - Tránh chân strapping (GPIO 0, 2, 5, 12, 15) cho Relay để không đóng ngoài ý muốn khi boot.
 */

#ifndef CONFIG_H
#define CONFIG_H

#include <Arduino.h>

// ============================================================================
// 1. CẤU HÌNH CHÂN GPIO PHẦN CỨNG
// ============================================================================

// --- Mạch Relay 4 kênh (Active HIGH: HIGH = đóng relay, LOW = ngắt relay) ---
constexpr uint8_t PIN_RELAY_SPEED_1 = 25;  // Relay tốc độ gió 1
constexpr uint8_t PIN_RELAY_SPEED_2 = 26;  // Relay tốc độ gió 2
constexpr uint8_t PIN_RELAY_SPEED_3 = 27;  // Relay tốc độ gió 3
constexpr uint8_t PIN_RELAY_OSC     = 33;  // Relay đảo gió (quay 2 bên)

constexpr uint8_t RELAY_ON_LEVEL    = HIGH;
constexpr uint8_t RELAY_OFF_LEVEL   = LOW;

// --- 5 Nút nhấn vật lý (INPUT_PULLUP: nhấn = LOW) ---
constexpr uint8_t PIN_BTN_POWER     = 32;  // Nút đóng/mở nguồn chính
constexpr uint8_t PIN_BTN_SPEED_1   = 13;  // Nút chọn tốc độ gió 1
constexpr uint8_t PIN_BTN_SPEED_2   = 18;  // Nút chọn tốc độ gió 2
constexpr uint8_t PIN_BTN_SPEED_3   = 19;  // Nút chọn tốc độ gió 3
constexpr uint8_t PIN_BTN_OSC       = 23;  // Nút bật/tắt đảo gió

// --- Cảm biến nhiệt độ DS18B20 (1-Wire, cần trở kéo lên 4.7kΩ) ---
constexpr uint8_t PIN_DS18B20       = 4;

// --- Màn hình OLED 0.96 inch I2C (SSD1306 128x64) ---
constexpr uint8_t PIN_OLED_SDA      = 21;
constexpr uint8_t PIN_OLED_SCL      = 22;
constexpr uint8_t OLED_I2C_ADDR     = 0x3C;
constexpr uint8_t OLED_WIDTH        = 128;
constexpr uint8_t OLED_HEIGHT       = 64;

// ============================================================================
// 2. HẰNG SỐ THỜI GIAN (NON-BLOCKING, ĐƠN VỊ: ms)
// ============================================================================

// Thời gian trễ khóa liên động khi chuyển giữa các số gió (50ms - 100ms)
constexpr unsigned long RELAY_DEAD_TIME_MS          = 80UL;

// Thời gian chống dội nút nhấn vật lý
constexpr unsigned long BUTTON_DEBOUNCE_MS          = 50UL;

// Chu kỳ đọc cảm biến DS18B20 và thời gian chờ chuyển đổi 12-bit (không chặn)
constexpr unsigned long TEMP_READ_INTERVAL_MS       = 2000UL;
constexpr unsigned long TEMP_CONVERSION_WAIT_MS     = 800UL;

// Chu kỳ làm mới màn hình OLED (khi không có thay đổi đột ngột)
constexpr unsigned long OLED_REFRESH_INTERVAL_MS    = 500UL;

// Chu kỳ thử kết nối lại WiFi / Blynk và gửi nhiệt độ lên Blynk
constexpr unsigned long WIFI_RECONNECT_INTERVAL_MS  = 15000UL;
constexpr unsigned long BLYNK_RECONNECT_INTERVAL_MS = 10000UL;
constexpr unsigned long BLYNK_TEMP_PUSH_INTERVAL_MS = 3000UL;

// Chu kỳ đồng bộ lịch trình từ Google Calendar (qua Apps Script)
constexpr unsigned long CALENDAR_SYNC_INTERVAL_MS   = 30000UL;
constexpr unsigned long CALENDAR_INITIAL_DELAY_MS   = 4000UL;
constexpr uint16_t      CALENDAR_HTTP_TIMEOUT_MS    = 6000U;

// ============================================================================
// 3. NGƯỠNG NHIỆT ĐỘ MẶC ĐỊNH CHO CHẾ ĐỘ AUTO (°C)
// ============================================================================
// Sử dụng độ trễ nhiệt (Hysteresis ±0.5°C) quanh mỗi ngưỡng:
// - Quạt TẮT khi nhiệt độ <= AUTO_TEMP_LOW - HYSTERESIS
// - Quạt BẬT mức 1 khi nhiệt độ >= AUTO_TEMP_LOW + HYSTERESIS
// - Quạt TĂNG mức 2 khi nhiệt độ >= AUTO_TEMP_MED + HYSTERESIS (giảm về 1 khi <= MED - HYS)
// - Quạt TĂNG mức 3 khi nhiệt độ >= AUTO_TEMP_HIGH + HYSTERESIS (giảm về 2 khi <= HIGH - HYS)
constexpr float AUTO_TEMP_LOW_DEFAULT   = 26.0f;  // Ngưỡng tắt/bật mức 1
constexpr float AUTO_TEMP_MED_DEFAULT   = 29.0f;  // Ngưỡng mức 2
constexpr float AUTO_TEMP_HIGH_DEFAULT  = 32.0f;  // Ngưỡng mức 3
constexpr float AUTO_TEMP_HYSTERESIS    = 0.5f;   // Độ trễ nhiệt chống nhảy relay liên tục

// ============================================================================
// 4. ÁNH XẠ BLYNK VIRTUAL PINS (BLYNK IOT)
// ============================================================================
#define VPIN_POWER          V0  // Switch (0/1): Đóng/mở nguồn chính
#define VPIN_SPEED          V1  // Integer (0..3): Chọn tốc độ gió (0=Tắt, 1..3=Số 1..3)
#define VPIN_OSC            V2  // Switch (0/1): Bật/tắt đảo gió
#define VPIN_AUTO_MODE      V3  // Switch (0/1): Bật/tắt chế độ Auto theo nhiệt độ
#define VPIN_TEMPERATURE    V4  // Double (°C): Hiển thị nhiệt độ hiện tại
#define VPIN_STATUS_TEXT    V5  // String: Trạng thái hoạt động (Manual/Auto/Schedule)
#define VPIN_TEMP_LOW       V6  // Double (°C): Cấu hình ngưỡng nhiệt độ tắt/bật mức 1
#define VPIN_TEMP_MED       V7  // Double (°C): Cấu hình ngưỡng nhiệt độ mức 2
#define VPIN_TEMP_HIGH      V8  // Double (°C): Cấu hình ngưỡng nhiệt độ mức 3

#endif // CONFIG_H
