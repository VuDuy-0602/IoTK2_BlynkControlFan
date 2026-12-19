/**
 * @file    fan_control.h
 * @brief   Quản lý trạng thái quạt, điều khiển 4 relay với khóa liên động an toàn (Interlock)
 *          và logic điều chỉnh tốc độ theo nhiệt độ (Auto + Hysteresis).
 */

#ifndef FAN_CONTROL_H
#define FAN_CONTROL_H

#include <Arduino.h>

// Các mức tốc độ gió của quạt
enum class FanSpeed : uint8_t {
    OFF     = 0,
    SPEED_1 = 1,
    SPEED_2 = 2,
    SPEED_3 = 3
};

// Chế độ vận hành hiện tại của hệ thống
enum class ControlMode : uint8_t {
    MANUAL   = 0,  // Điều khiển thủ công (Nút nhấn hoặc Blynk)
    AUTO     = 1,  // Tự động theo cảm biến nhiệt độ DS18B20 (bật/tắt qua Blynk)
    SCHEDULE = 2   // Tự động theo lịch trình Google Calendar
};

// Nguồn phát sinh lệnh điều khiển để áp dụng thứ tự ưu tiên
enum class ControlSource : uint8_t {
    PHYSICAL_BUTTON   = 0,  // Ưu tiên cao nhất: nút nhấn vật lý
    BLYNK_APP         = 1,  // Ứng dụng Blynk IoT
    AUTO_TEMP         = 2,  // Bộ điều khiển nhiệt độ tự động
    CALENDAR_SCHEDULE = 3   // Lịch trình Google Calendar
};

// Ngưỡng nhiệt độ cho chế độ Auto (°C)
struct AutoTempThresholds {
    float low;   // Ngưỡng tắt quạt / bật số 1
    float med;   // Ngưỡng chuyển giữa số 1 và số 2
    float high;  // Ngưỡng chuyển giữa số 2 và số 3
};

// Toàn bộ trạng thái hiện tại của quạt
struct FanState {
    bool        power;                // Trạng thái nguồn chính (true = BẬT)
    FanSpeed    targetSpeed;          // Tốc độ gió mong muốn
    FanSpeed    actualSpeed;          // Tốc độ gió thực tế đang đóng trên relay
    FanSpeed    lastActiveSpeed;      // Tốc độ gần nhất để khôi phục khi bật nguồn
    bool        oscillation;          // Trạng thái đảo gió (quay 2 bên)
    ControlMode mode;                 // Chế độ hiện tại (MANUAL / AUTO / SCHEDULE)
    bool        scheduleUseAutoTemp;  // True nếu lịch trình yêu cầu chạy theo nhiệt độ Auto
    bool        relaySwitching;       // True khi đang ở khoảng trễ an toàn (dead-time)
};

// Khởi tạo 4 chân relay ở trạng thái an toàn (LOW)
void fanControlInit();

// Cập nhật máy trạng thái khóa liên động relay (gọi liên tục trong loop, non-blocking)
void fanControlUpdate();

// Các hàm ra lệnh điều khiển quạt
void fanSetPower(bool on, ControlSource source);
void fanTogglePower(ControlSource source);
void fanSetSpeed(FanSpeed speed, ControlSource source);
void fanSetOscillation(bool on, ControlSource source);
void fanToggleOscillation(ControlSource source);

// Bật/tắt chế độ Auto theo nhiệt độ (chỉ cho phép bật từ Blynk)
void fanSetAutoMode(bool enable, ControlSource source);

// Áp dụng lệnh từ lịch trình Google Calendar
void fanApplySchedule(bool active, bool useAutoMode, FanSpeed speed, bool osc);

// Cập nhật logic điều khiển tốc độ theo nhiệt độ (áp dụng Hysteresis)
void fanEvaluateTemperature(float tempC, bool tempValid);

// Cấu hình và đọc ngưỡng nhiệt độ Auto
void fanSetAutoThresholds(float low, float med, float high);
AutoTempThresholds fanGetAutoThresholds();

// Truy xuất trạng thái quạt và cờ đồng bộ
const FanState& fanGetState();
bool fanConsumeStateChanged();       // Trả về true nếu trạng thái logic vừa thay đổi (để đồng bộ Blynk/OLED)
bool fanConsumeManualOverride();     // Trả về true nếu người dùng vừa can thiệp tay (để khóa sự kiện Calendar hiện tại)

// Hàm tiện ích chuyển đổi sang chuỗi ngắn gọn
const char* fanModeToString(ControlMode mode);

#endif // FAN_CONTROL_H
