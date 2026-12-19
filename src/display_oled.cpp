/**
 * @file    display_oled.cpp
 * @brief   Triển khai giao diện màn hình OLED 128x64 hiển thị nhiệt độ, tốc độ gió,
 *          trạng thái quay, chế độ (Manual/Auto/Schedule) và kết nối WiFi/Blynk.
 */

#include "display_oled.h"
#include "config.h"

#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

namespace {

Adafruit_SSD1306 gDisplay(OLED_WIDTH, OLED_HEIGHT, &Wire, -1);
bool             gOledReady     = false;
unsigned long    gLastRefreshMs = 0;

// Vẽ 3 cột biểu thị tốc độ gió trực quan ở bên phải màn hình
void drawSpeedBars(uint8_t level, bool powerOn) {
    constexpr int16_t baseX   = 96;
    constexpr int16_t baseY   = 44;
    constexpr int16_t barW    = 7;
    constexpr int16_t barGap  = 3;

    for (uint8_t i = 1; i <= 3; ++i) {
        int16_t h = i * 7;  // Chiều cao 7, 14, 21 px
        int16_t x = baseX + (i - 1) * (barW + barGap);
        int16_t y = baseY - h;

        if (powerOn && level >= i) {
            gDisplay.fillRect(x, y, barW, h, SSD1306_WHITE);
        } else {
            gDisplay.drawRect(x, y, barW, h, SSD1306_WHITE);
        }
    }
}

void renderScreen(const DisplayData& data) {
    gDisplay.clearDisplay();
    gDisplay.setTextColor(SSD1306_WHITE);

    // --- DÒNG 1 (y = 0..10): Chế độ & Trạng thái WiFi/Blynk ---
    gDisplay.setTextSize(1);
    gDisplay.setCursor(0, 1);
    gDisplay.printf("[%s]", fanModeToString(data.fan.mode));

    // Góc phải: Trạng thái WiFi (W) và Blynk (B)
    gDisplay.setCursor(62, 1);
    gDisplay.printf("W:%s B:%s",
                    data.wifiConnected ? "OK" : "--",
                    data.blynkConnected ? "OK" : "--");
    gDisplay.drawFastHLine(0, 12, OLED_WIDTH, SSD1306_WHITE);

    // --- KHU VỰC GIỮA (y = 16..46): Nhiệt độ lớn + Trạng thái quạt & thanh tốc độ ---
    gDisplay.setTextSize(2);
    gDisplay.setCursor(0, 18);
    if (data.tempValid) {
        gDisplay.printf("%.1fC", data.tempC);
    } else {
        gDisplay.print("--.-C");
    }

    // Dòng nhỏ phía dưới nhiệt độ hiển thị trạng thái nguồn & tốc độ
    gDisplay.setTextSize(1);
    gDisplay.setCursor(0, 38);
    if (data.fan.power) {
        gDisplay.printf("QUAT: SO %u%s",
                        static_cast<uint8_t>(data.fan.targetSpeed),
                        data.fan.relaySwitching ? "*" : "");
    } else {
        gDisplay.print("QUAT: TAT");
    }

    // Biểu đồ cột tốc độ gió góc phải
    drawSpeedBars(static_cast<uint8_t>(data.fan.targetSpeed), data.fan.power);

    // --- DÒNG CUỐI (y = 50..63): Đảo gió & Lịch trình ---
    gDisplay.drawFastHLine(0, 50, OLED_WIDTH, SSD1306_WHITE);
    gDisplay.setTextSize(1);
    gDisplay.setCursor(0, 54);
    gDisplay.printf("Quay:%s", (data.fan.power && data.fan.oscillation) ? "BAT" : "TAT");

    gDisplay.setCursor(60, 54);
    if (data.scheduleActive) {
        gDisplay.print("Lich:CHAY");
    } else if (data.fan.mode == ControlMode::AUTO) {
        AutoTempThresholds th = fanGetAutoThresholds();
        gDisplay.printf("A:%.0f-%.0fC", th.low, th.high);
    } else {
        gDisplay.print("Lich:CHO");
    }

    gDisplay.display();
}

}  // namespace

void displayOledInit() {
    Wire.begin(PIN_OLED_SDA, PIN_OLED_SCL);

    if (!gDisplay.begin(SSD1306_SWITCHCAPVCC, OLED_I2C_ADDR)) {
        gOledReady = false;
        Serial.println(F("[OLED] Canh bao: Khong tim thay man hinh SSD1306 (0x3C)"));
        return;
    }

    gOledReady = true;
    gDisplay.clearDisplay();
    gDisplay.setTextColor(SSD1306_WHITE);
    gDisplay.setTextSize(1);
    gDisplay.setCursor(16, 18);
    gDisplay.println(F("SMART FAN ESP32"));
    gDisplay.setCursor(14, 34);
    gDisplay.println(F("Dang khoi dong..."));
    gDisplay.display();

    gLastRefreshMs = millis();
    Serial.println(F("[OLED] Khoi tao man hinh SSD1306 128x64 thanh cong"));
}

void displayOledUpdate(const DisplayData& data, bool forceRefresh) {
    if (!gOledReady) {
        return;
    }

    const unsigned long now = millis();
    if (!forceRefresh && (now - gLastRefreshMs) < OLED_REFRESH_INTERVAL_MS) {
        return;
    }

    renderScreen(data);
    gLastRefreshMs = now;
}
