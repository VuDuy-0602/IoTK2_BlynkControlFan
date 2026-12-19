/**
 * @file    button_handler.cpp
 * @brief   Triển khai chống dội 5 nút nhấn vật lý dùng millis() (Non-Blocking).
 */

#include "button_handler.h"
#include "config.h"

namespace {

struct ButtonState {
    uint8_t       pin;
    int           lastRawState;
    int           stableState;
    unsigned long lastDebounceMs;
    bool          pressedEvent;
};

ButtonState gButtons[static_cast<size_t>(ButtonId::COUNT)] = {
    {PIN_BTN_POWER,   HIGH, HIGH, 0, false},
    {PIN_BTN_SPEED_1, HIGH, HIGH, 0, false},
    {PIN_BTN_SPEED_2, HIGH, HIGH, 0, false},
    {PIN_BTN_SPEED_3, HIGH, HIGH, 0, false},
    {PIN_BTN_OSC,     HIGH, HIGH, 0, false}
};

}  // namespace

void buttonHandlerInit() {
    for (size_t i = 0; i < static_cast<size_t>(ButtonId::COUNT); ++i) {
        pinMode(gButtons[i].pin, INPUT_PULLUP);
        int initialRead           = digitalRead(gButtons[i].pin);
        gButtons[i].lastRawState  = initialRead;
        gButtons[i].stableState   = initialRead;
        gButtons[i].lastDebounceMs = millis();
        gButtons[i].pressedEvent  = false;
    }
    Serial.println(F("[BTN] Khoi tao 5 nut nhan vat ly (INPUT_PULLUP) thanh cong"));
}

void buttonHandlerUpdate() {
    const unsigned long now = millis();

    for (size_t i = 0; i < static_cast<size_t>(ButtonId::COUNT); ++i) {
        ButtonState& btn = gButtons[i];
        int rawReading   = digitalRead(btn.pin);

        // Nếu tín hiệu thay đổi do nhiễu cơ khí -> đặt lại bộ đếm debounce
        if (rawReading != btn.lastRawState) {
            btn.lastDebounceMs = now;
            btn.lastRawState   = rawReading;
        }

        // Nếu trạng thái giữ ổn định vượt quá thời gian debounce
        if ((now - btn.lastDebounceMs) >= BUTTON_DEBOUNCE_MS) {
            if (rawReading != btn.stableState) {
                btn.stableState = rawReading;

                // Phát hiện cạnh xuống (nhấn nút với INPUT_PULLUP = LOW)
                if (btn.stableState == LOW) {
                    btn.pressedEvent = true;
                }
            }
        }
    }
}

bool buttonWasPressed(ButtonId id) {
    const size_t idx = static_cast<size_t>(id);
    if (idx >= static_cast<size_t>(ButtonId::COUNT)) {
        return false;
    }

    if (gButtons[idx].pressedEvent) {
        gButtons[idx].pressedEvent = false;
        return true;
    }
    return false;
}
