# AGENTS.md — Dự án Quạt Điện Dân Dụng Thông Minh (ESP32 + Blynk + Calendar)

## 1. Tổng quan & Mục tiêu dự án
- **Mục tiêu:** Điều khiển quạt điện dân dụng AC thông qua ESP32 kết hợp nút nhấn vật lý, cảm biến nhiệt độ, màn hình OLED, ứng dụng Blynk IoT và lịch trình Google Calendar.
- **Tiêu chuẩn code:** Dự án dùng để báo cáo và chấm điểm trên lớp. Code phải sạch, dễ đọc, tách module rõ ràng, có cơ chế an toàn điện và hoạt động ổn định (non-blocking).
- **Ngôn ngữ giao tiếp:** Mọi phản hồi, giải thích và comment trong mã nguồn **bắt buộc dùng Tiếng Việt** (ngắn gọn, đúng thuật ngữ kỹ thuật).

---

## 2. Môi trường phát triển (PlatformIO)
Cấu hình `platformio.ini` hiện tại:
```ini
[env:esp32doit-devkit-v1]
platform = espressif32
board = esp32doit-devkit-v1
framework = arduino
upload_port = COM7
monitor_speed = 115200
```
- Khi cần thêm thư viện mới (`Blynk`, `OneWire`, `DallasTemperature`, `Adafruit SSD1306`, `Adafruit GFX Library`, `ArduinoJson`,...), phải khai báo rõ vào `lib_deps` trong `platformio.ini`.
- Không hardcode mật khẩu WiFi, `BLYNK_AUTH_TOKEN` hoặc URL Google Apps Script trực tiếp vào file logic; tách riêng vào file `include/secrets.h` (và thêm vào `.gitignore`).

---

## 3. Thông số phần cứng & Quy ước GPIO
- **Vi điều khiển:** ESP32 DevKit V1.
- **Mạch Relay (4 kênh — Kích mức cao / Active HIGH):**
  - `HIGH` = Đóng relay (bật thiết bị), `LOW` = Ngắt relay (tắt thiết bị).
  - Gồm: 3 kênh cho 3 số gió (`SPEED_1`, `SPEED_2`, `SPEED_3`) và 1 kênh cho đảo gió/quay 2 bên (`OSC`).
  - Khởi tạo trạng thái ban đầu: Tất cả relay phải ở mức `LOW` ngay khi khởi động (`setup()`).
- **Nút nhấn vật lý (5 nút nhấn nhả — Tactile Button):**
  - Cấu hình `INPUT_PULLUP` (nhấn = `LOW`), bắt buộc có chống dội (debounce) bằng phần mềm (non-blocking).
  - Chức năng 5 nút:
    1. `BTN_POWER`: Công tắc đóng/mở nguồn chính.
    2. `BTN_SPEED_1`: Chọn tốc độ gió 1.
    3. `BTN_SPEED_2`: Chọn tốc độ gió 2.
    4. `BTN_SPEED_3`: Chọn tốc độ gió 3.
    5. `BTN_OSC`: Bật/tắt chế độ quay sang 2 bên (đảo gió).
- **Cảm biến nhiệt độ:** DS18B20 (giao tiếp 1-Wire, cần điện trở kéo lên 4.7kΩ).
- **Màn hình hiển thị:** OLED 0.96 inch I2C (128x64, địa chỉ mặc định `0x3C`, chân mặc định `SDA = GPIO 21`, `SCL = GPIO 22`). Hiển thị: nhiệt độ hiện tại, tốc độ gió, trạng thái quay, chế độ (Manual / Auto / Schedule) và trạng thái WiFi/Blynk.
- **Quy tắc chọn chân GPIO (hiện chưa chốt sơ đồ chân):**
  - Tập trung toàn bộ định nghĩa chân tại `include/config.h`.
  - **Không dùng** các chân chỉ nhận tín hiệu (`GPIO 34, 35, 36, 39`) để điều khiển Relay.
  - **Tránh dùng** các chân strapping (`GPIO 0, 2, 12, 15`) cho Relay để không gây đóng relay ngoài ý muốn khi ESP32 boot.

---

## 4. Kiến trúc phần mềm (Modular & Non-Blocking)
Tách mã nguồn thành các module độc lập trong `include/` và `src/`:
- `config.h`: Định nghĩa chân GPIO, hằng số thời gian, ngưỡng nhiệt độ mặc định, ánh xạ Blynk Virtual Pins.
- `secrets.h`: Chứa WiFi SSID/Pass, Blynk Template/Token, URL Apps Script.
- `fan_control.h / .cpp`: Quản lý trạng thái quạt, điều khiển 4 relay và thực thi khóa liên động.
- `button_handler.h / .cpp`: Đọc và debounce 5 nút nhấn vật lý.
- `temp_sensor.h / .cpp`: Đọc cảm biến DS18B20 theo chu kỳ (không chặn luồng).
- `display_oled.h / .cpp`: Cập nhật giao diện OLED khi dữ liệu thay đổi hoặc theo chu kỳ.
- `blynk_handler.h / .cpp`: Kết nối Blynk IoT (bản mới), nhận lệnh điều khiển và đồng bộ trạng thái 2 chiều.
- `calendar_sync.h / .cpp`: Gửi HTTP GET tới Google Apps Script Web App định kỳ để lấy lịch trình từ Google Calendar.

**Quy tắc Non-Blocking (Bắt buộc):**
- **Tuyệt đối không dùng `delay()`** trong `loop()` hoặc trong các hàm được gọi liên tục (tránh rớt kết nối Blynk và đơ nút nhấn).
- Mọi tác vụ định kỳ, chống dội nút nhấn, và thời gian trễ chuyển mạch relay đều phải dùng `millis()` hoặc `BlynkTimer`.

---

## 5. Logic điều khiển & Quy tắc an toàn (Bắt buộc)

### 5.1. Khóa liên động Relay (Interlock — An toàn cháy nổ)
- **TUYỆT ĐỐI KHÔNG** để 2 relay tốc độ gió (`SPEED_1`, `SPEED_2`, `SPEED_3`) đóng cùng một lúc (gây chập cuộn dây động cơ quạt AC).
- Khi chuyển từ số gió này sang số gió khác, bắt buộc thực hiện theo máy trạng thái (State Machine) non-blocking:
  1. Ngắt toàn bộ 3 relay tốc độ gió (`LOW`).
  2. Chờ khoảng thời gian trễ an toàn (`DEAD_TIME_MS`, từ `50ms` đến `100ms`) bằng `millis()`.
  3. Đóng relay của tốc độ gió mới (`HIGH`).
- Khi tắt nguồn chính (`POWER = OFF`), phải ngắt cả 3 relay tốc độ gió và relay đảo gió (`OSC`).

### 5.2. Logic điều khiển theo nhiệt độ (Chế độ Auto)
- Khi nhiệt độ **tăng vượt ngưỡng trên** -> tự động tăng số gió.
- Khi nhiệt độ **giảm dưới ngưỡng dưới** -> tự động giảm số gió; nếu giảm xuống **khoảng nhiệt độ tắt đặt trước** -> tự động tắt quạt.
- Áp dụng độ trễ nhiệt (**Hysteresis**, ví dụ `±0.5°C`) để tránh hiện tượng relay đóng/ngắt liên tục khi nhiệt độ dao động sát ngưỡng.

### 5.3. Thứ tự ưu tiên điều khiển
1. **Ưu tiên cao nhất — Thao tác tay (Nút nhấn vật lý):** Luôn phản hồi tức thì. Nếu quạt đang ở chế độ `Auto` mà người dùng bấm nút nguồn hoặc nút tốc độ, hệ thống phải tự động tắt chế độ `Auto` (chuyển về `Manual`) và đồng bộ ngược trạng thái lên Blynk.
2. **Chế độ Auto (Nhiệt độ):** Chỉ được bật/tắt thông qua ứng dụng **Blynk**.
3. **Lịch trình (Google Calendar):** Khi đến khung giờ đặt trên Calendar, hệ thống tự động bật quạt theo chế độ đã cấu hình. Nếu người dùng bấm tắt bằng tay trong khung giờ đó, tôn trọng thao tác tay (không tự bật lại ngay lập tức cho cùng sự kiện đó).

---

## 6. Quy trình làm việc & Tự kiểm tra của AI (`agy`)
Trước khi báo cáo hoàn thành bất kỳ tác vụ nào (thêm tính năng, sửa lỗi, tái cấu trúc code), `agy` **BẮT BUỘC** thực hiện đủ các bước sau:
1. **Kiểm tra quy tắc an toàn:** Rà soát lại khóa liên động relay và đảm bảo không có `delay()` gây nghẽn `loop()`.
2. **Biên dịch tự động:** Chạy lệnh `pio run` trên terminal.
3. **Vòng lặp tự sửa lỗi:**
   - Nếu `pio run` báo lỗi biên dịch (error) hoặc cảnh báo nghiêm trọng (warning), tự đọc log lỗi, phân tích nguyên nhân, sửa code và chạy lại `pio run`.
   - **Chỉ được phép báo hoàn thành** khi lệnh `pio run` trả về `[SUCCESS]` không còn lỗi.
4. **Tóm tắt thay đổi:** Báo cáo ngắn gọn bằng Tiếng Việt những file đã tạo/sửa, lý do thay đổi và hướng dẫn kiểm thử (nếu có).

