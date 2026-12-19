/**
 * @file    button_handler.h
 * @brief   Đọc và chống dội (debounce) 5 nút nhấn vật lý theo cơ chế non-blocking.
 */

#ifndef BUTTON_HANDLER_H
#define BUTTON_HANDLER_H

#include <Arduino.h>

enum class ButtonId : uint8_t {
    POWER   = 0,
    SPEED_1 = 1,
    SPEED_2 = 2,
    SPEED_3 = 3,
    OSC     = 4,
    COUNT   = 5
};

// Khởi tạo 5 chân nút nhấn với INPUT_PULLUP
void buttonHandlerInit();

// Quét và chống dội nút nhấn (gọi liên tục trong loop, không dùng delay)
void buttonHandlerUpdate();

// Kiểm tra và xóa cờ sự kiện vừa nhấn của từng nút (mỗi lần nhấn chỉ trả về true 1 lần)
bool buttonWasPressed(ButtonId id);

#endif // BUTTON_HANDLER_H
