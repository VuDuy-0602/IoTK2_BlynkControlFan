/**
 * @file    fan_control.cpp
 * @brief   Triển khai điều khiển quạt với máy trạng thái khóa liên động Relay (Non-Blocking)
 *          và thuật toán điều khiển nhiệt độ Auto có độ trễ nhiệt (Hysteresis).
 */

#include "fan_control.h"
#include "config.h"

namespace {

// Máy trạng thái khóa liên động chuyển mạch relay tốc độ gió
enum class RelaySwitchState : uint8_t {
    IDLE = 0,
    DEAD_TIME_WAIT = 1
};

FanState           gState;
AutoTempThresholds gThresholds;
RelaySwitchState   gSwitchState       = RelaySwitchState::IDLE;
unsigned long      gLastAllSpeedOffMs = 0;
bool               gStateChanged      = false;
bool               gManualOverride    = false;

// Ngắt lập tức toàn bộ 3 relay tốc độ gió (An toàn cháy nổ cuộn dây)
void turnOffAllSpeedRelays() {
    digitalWrite(PIN_RELAY_SPEED_1, RELAY_OFF_LEVEL);
    digitalWrite(PIN_RELAY_SPEED_2, RELAY_OFF_LEVEL);
    digitalWrite(PIN_RELAY_SPEED_3, RELAY_OFF_LEVEL);
}

// Đóng duy nhất 1 relay tốc độ gió, đảm bảo 2 relay còn lại ở mức ngắt
void energizeSingleSpeedRelay(FanSpeed speed) {
    digitalWrite(PIN_RELAY_SPEED_1, (speed == FanSpeed::SPEED_1) ? RELAY_ON_LEVEL : RELAY_OFF_LEVEL);
    digitalWrite(PIN_RELAY_SPEED_2, (speed == FanSpeed::SPEED_2) ? RELAY_ON_LEVEL : RELAY_OFF_LEVEL);
    digitalWrite(PIN_RELAY_SPEED_3, (speed == FanSpeed::SPEED_3) ? RELAY_ON_LEVEL : RELAY_OFF_LEVEL);
}

// Cập nhật relay đảo gió (chỉ cho phép đóng khi quạt đang bật nguồn)
void updateOscRelayHardware() {
    bool shouldOsc = gState.power && gState.oscillation;
    digitalWrite(PIN_RELAY_OSC, shouldOsc ? RELAY_ON_LEVEL : RELAY_OFF_LEVEL);
}

// Thực thi máy trạng thái khóa liên động relay tốc độ gió
void processRelayInterlock() {
    FanSpeed desiredSpeed = gState.power ? gState.targetSpeed : FanSpeed::OFF;

    // 1. Khi cần tắt quạt: ngắt ngay toàn bộ 3 relay tốc độ và relay đảo gió
    if (desiredSpeed == FanSpeed::OFF) {
        if (gState.actualSpeed != FanSpeed::OFF || gSwitchState != RelaySwitchState::IDLE) {
            turnOffAllSpeedRelays();
            gState.actualSpeed    = FanSpeed::OFF;
            gLastAllSpeedOffMs    = millis();
            gSwitchState          = RelaySwitchState::IDLE;
            gState.relaySwitching = false;
        }
        updateOscRelayHardware();
        return;
    }

    // 2. Nếu phần cứng đã khớp với tốc độ mong muốn thì chỉ cần đồng bộ relay đảo gió
    if (gState.actualSpeed == desiredSpeed && gSwitchState == RelaySwitchState::IDLE) {
        updateOscRelayHardware();
        return;
    }

    // 3. Nếu đang có 1 relay tốc độ khác đóng -> ngắt ngay toàn bộ và bắt đầu đếm dead-time
    if (gState.actualSpeed != FanSpeed::OFF && gState.actualSpeed != desiredSpeed) {
        turnOffAllSpeedRelays();
        gState.actualSpeed    = FanSpeed::OFF;
        gLastAllSpeedOffMs    = millis();
        gSwitchState          = RelaySwitchState::DEAD_TIME_WAIT;
        gState.relaySwitching = true;
        updateOscRelayHardware();
        return;
    }

    // 4. Hiện tại cả 3 relay tốc độ đều đang ngắt -> kiểm tra đủ thời gian trễ an toàn chưa
    unsigned long elapsedMs = millis() - gLastAllSpeedOffMs;
    if (elapsedMs >= RELAY_DEAD_TIME_MS) {
        energizeSingleSpeedRelay(desiredSpeed);
        gState.actualSpeed    = desiredSpeed;
        gSwitchState          = RelaySwitchState::IDLE;
        gState.relaySwitching = false;
    } else {
        // Đảm bảo chắc chắn cả 3 relay tốc độ vẫn đang ngắt trong lúc chờ dead-time
        turnOffAllSpeedRelays();
        gSwitchState          = RelaySwitchState::DEAD_TIME_WAIT;
        gState.relaySwitching = true;
    }

    updateOscRelayHardware();
}

// Đánh dấu thay đổi trạng thái để đồng bộ ra OLED và Blynk
void markStateChanged() {
    gStateChanged = true;
}

// Khi có thao tác tay (nút nhấn vật lý hoặc thao tác thủ công trên Blynk)
void handleManualIntervention(ControlSource source) {
    if (source == ControlSource::PHYSICAL_BUTTON || source == ControlSource::BLYNK_APP) {
        if (gState.mode == ControlMode::AUTO) {
            gState.mode = ControlMode::MANUAL;
            Serial.println(F("[FAN] Nguoi dung thao tac tay -> Tu dong thoat che do AUTO"));
        } else if (gState.mode == ControlMode::SCHEDULE) {
            gState.mode                = ControlMode::MANUAL;
            gState.scheduleUseAutoTemp = false;
            Serial.println(F("[FAN] Nguoi dung thao tac tay -> Ghi de lich trinh hien tai"));
        }
        gManualOverride = true;
    }
}

}  // namespace

void fanControlInit() {
    // Thiết lập mức LOW trước khi chuyển sang OUTPUT để tránh xung đóng relay lúc boot
    digitalWrite(PIN_RELAY_SPEED_1, RELAY_OFF_LEVEL);
    digitalWrite(PIN_RELAY_SPEED_2, RELAY_OFF_LEVEL);
    digitalWrite(PIN_RELAY_SPEED_3, RELAY_OFF_LEVEL);
    digitalWrite(PIN_RELAY_OSC, RELAY_OFF_LEVEL);

    pinMode(PIN_RELAY_SPEED_1, OUTPUT);
    pinMode(PIN_RELAY_SPEED_2, OUTPUT);
    pinMode(PIN_RELAY_SPEED_3, OUTPUT);
    pinMode(PIN_RELAY_OSC, OUTPUT);

    // Chốt lại toàn bộ relay ở mức ngắt (LOW)
    turnOffAllSpeedRelays();
    digitalWrite(PIN_RELAY_OSC, RELAY_OFF_LEVEL);

    // Khởi tạo trạng thái mặc định an toàn (tắt hoàn toàn)
    gState.power               = false;
    gState.targetSpeed         = FanSpeed::OFF;
    gState.actualSpeed         = FanSpeed::OFF;
    gState.lastActiveSpeed     = FanSpeed::SPEED_1;
    gState.oscillation         = false;
    gState.mode                = ControlMode::MANUAL;
    gState.scheduleUseAutoTemp = false;
    gState.relaySwitching      = false;

    gThresholds.low            = AUTO_TEMP_LOW_DEFAULT;
    gThresholds.med            = AUTO_TEMP_MED_DEFAULT;
    gThresholds.high           = AUTO_TEMP_HIGH_DEFAULT;

    gSwitchState               = RelaySwitchState::IDLE;
    gLastAllSpeedOffMs         = millis();
    gStateChanged              = true;
    gManualOverride            = false;

    Serial.println(F("[FAN] Khoi tao 4 relay o trang thai AN TOAN (LOW)"));
}

void fanControlUpdate() {
    processRelayInterlock();
}

void fanSetPower(bool on, ControlSource source) {
    handleManualIntervention(source);

    if (on) {
        gState.power = true;
        if (gState.targetSpeed == FanSpeed::OFF) {
            gState.targetSpeed = (gState.lastActiveSpeed == FanSpeed::OFF)
                                     ? FanSpeed::SPEED_1
                                     : gState.lastActiveSpeed;
        }
    } else {
        gState.power       = false;
        gState.targetSpeed = FanSpeed::OFF;
        gState.oscillation = false;  // Tắt nguồn thì tắt luôn trạng thái đảo gió
    }

    processRelayInterlock();
    markStateChanged();
}

void fanTogglePower(ControlSource source) {
    fanSetPower(!gState.power, source);
}

void fanSetSpeed(FanSpeed speed, ControlSource source) {
    handleManualIntervention(source);

    if (speed == FanSpeed::OFF) {
        fanSetPower(false, source);
        return;
    }

    gState.power           = true;
    gState.targetSpeed     = speed;
    gState.lastActiveSpeed = speed;

    processRelayInterlock();
    markStateChanged();
}

void fanSetOscillation(bool on, ControlSource source) {
    // Đảo gió chỉ hoạt động khi quạt đang bật nguồn
    if (!gState.power) {
        gState.oscillation = false;
        updateOscRelayHardware();
        markStateChanged();
        return;
    }

    gState.oscillation = on;
    updateOscRelayHardware();
    markStateChanged();
    (void)source;
}

void fanToggleOscillation(ControlSource source) {
    fanSetOscillation(!gState.oscillation, source);
}

void fanSetAutoMode(bool enable, ControlSource source) {
    // Theo yêu cầu: chế độ Auto chỉ được bật/tắt thông qua Blynk
    if (source != ControlSource::BLYNK_APP) {
        return;
    }

    if (enable) {
        gState.mode                = ControlMode::AUTO;
        gState.scheduleUseAutoTemp = false;
        gManualOverride            = true;  // Ưu tiên thao tác từ người dùng so với lịch hiện tại
        Serial.println(F("[FAN] Da BAT che do AUTO theo nhiet do (tu Blynk)"));
    } else if (gState.mode == ControlMode::AUTO) {
        gState.mode = ControlMode::MANUAL;
        Serial.println(F("[FAN] Da TAT che do AUTO -> Chuyen ve MANUAL"));
    }

    markStateChanged();
}

void fanApplySchedule(bool active, bool useAutoMode, FanSpeed speed, bool osc) {
    if (active) {
        gState.mode                = ControlMode::SCHEDULE;
        gState.scheduleUseAutoTemp = useAutoMode;

        if (!useAutoMode) {
            if (speed == FanSpeed::OFF) {
                gState.power       = false;
                gState.targetSpeed = FanSpeed::OFF;
                gState.oscillation = false;
            } else {
                gState.power           = true;
                gState.targetSpeed     = speed;
                gState.lastActiveSpeed = speed;
                gState.oscillation     = osc;
            }
        } else {
            // Chế độ lịch trình kết hợp Auto nhiệt độ: giữ cờ đảo gió mong muốn
            gState.oscillation = osc;
        }
        Serial.println(F("[FAN] Ap dung cau hinh tu lich trinh Google Calendar"));
    } else {
        // Kết thúc sự kiện lịch trình: chỉ tắt quạt nếu hệ thống vẫn đang ở chế độ SCHEDULE
        if (gState.mode == ControlMode::SCHEDULE) {
            gState.mode                = ControlMode::MANUAL;
            gState.scheduleUseAutoTemp = false;
            gState.power               = false;
            gState.targetSpeed         = FanSpeed::OFF;
            gState.oscillation         = false;
            Serial.println(F("[FAN] Ket thuc lich trinh -> Tu dong tat quat"));
        }
    }

    processRelayInterlock();
    markStateChanged();
}

void fanEvaluateTemperature(float tempC, bool tempValid) {
    bool isAutoActive = (gState.mode == ControlMode::AUTO) ||
                        (gState.mode == ControlMode::SCHEDULE && gState.scheduleUseAutoTemp);

    if (!isAutoActive || !tempValid) {
        return;
    }

    const uint8_t currentLevel = gState.power ? static_cast<uint8_t>(gState.targetSpeed) : 0;
    uint8_t       nextLevel    = currentLevel;
    const float   h            = AUTO_TEMP_HYSTERESIS;

    // Tăng số gió khi nhiệt độ vượt ngưỡng trên (+Hysteresis)
    if (tempC >= gThresholds.high + h) {
        nextLevel = 3;
    } else if (tempC >= gThresholds.med + h) {
        if (currentLevel < 2) {
            nextLevel = 2;
        }
    } else if (tempC >= gThresholds.low + h) {
        if (currentLevel < 1) {
            nextLevel = 1;
        }
    }

    // Giảm số gió / tắt quạt khi nhiệt độ xuống dưới ngưỡng dưới (-Hysteresis)
    if (tempC <= gThresholds.low - h) {
        nextLevel = 0;
    } else if (tempC <= gThresholds.med - h) {
        if (currentLevel > 1) {
            nextLevel = 1;
        }
    } else if (tempC <= gThresholds.high - h) {
        if (currentLevel > 2) {
            nextLevel = 2;
        }
    }

    if (nextLevel == currentLevel) {
        return;
    }

    if (nextLevel == 0) {
        gState.power       = false;
        gState.targetSpeed = FanSpeed::OFF;
        gState.oscillation = false;
        Serial.printf("[AUTO] Nhiet do %.1fC <= %.1fC -> Tu dong TAT quat\n", tempC, gThresholds.low - h);
    } else {
        gState.power           = true;
        gState.targetSpeed     = static_cast<FanSpeed>(nextLevel);
        gState.lastActiveSpeed = gState.targetSpeed;
        Serial.printf("[AUTO] Nhiet do %.1fC -> Chuyen toc do so %u\n", tempC, nextLevel);
    }

    processRelayInterlock();
    markStateChanged();
}

void fanSetAutoThresholds(float low, float med, float high) {
    // Ràng buộc an toàn để các khoảng Hysteresis không bị chồng chéo (cách nhau tối thiểu 1.5°C)
    constexpr float MIN_GAP = 1.5f;
    if (low < 15.0f || high > 50.0f) {
        return;
    }
    if ((med - low) < MIN_GAP || (high - med) < MIN_GAP) {
        return;
    }

    gThresholds.low  = low;
    gThresholds.med  = med;
    gThresholds.high = high;
    markStateChanged();
}

AutoTempThresholds fanGetAutoThresholds() {
    return gThresholds;
}

const FanState& fanGetState() {
    return gState;
}

bool fanConsumeStateChanged() {
    bool changed  = gStateChanged;
    gStateChanged = false;
    return changed;
}

bool fanConsumeManualOverride() {
    bool triggered  = gManualOverride;
    gManualOverride = false;
    return triggered;
}

const char* fanModeToString(ControlMode mode) {
    switch (mode) {
        case ControlMode::AUTO:
            return "AUTO";
        case ControlMode::SCHEDULE:
            return "SCHED";
        case ControlMode::MANUAL:
        default:
            return "MANUAL";
    }
}
