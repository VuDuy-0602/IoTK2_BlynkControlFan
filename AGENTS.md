# AGENTS.md

## 1. Môi trường & Phần cứng mặc định
- **Nền tảng:** PlatformIO (`espressif32`), framework `arduino`, bo mạch mặc định `esp32doit-devkit-v1` (kiểm tra `platformio.ini` trước khi sửa).
- **Cấu hình Serial:** Mặc định tốc độ `115200` baud (`monitor_speed = 115200`).
- **Tổ chức mã nguồn:**
  - `src/main.cpp`: Chương trình chính, giữ cấu trúc gọn gàng, tách hàm rõ ràng.
  - `include/secrets.h`: Lưu trữ thông tin nhạy cảm (Wi-Fi SSID, Password, API Key, Token). **Không bao giờ** ghi cứng mật khẩu vào `main.cpp`.
  - Nếu dự án dùng Web UI riêng (`index.html`, `style.css`), ưu tiên nhúng qua `board_build.embed_txtfiles` trong `platformio.ini` thay vì viết chuỗi HTML dài trong `main.cpp`.

## 2. Quy tắc sửa code
- **TUYỆT ĐỐI KHÔNG** viết lại toàn bộ file khi thêm hoặc sửa tính năng.
- Chỉ sửa dạng diff đúng vị trí cần thiết, giữ nguyên khung sườn logic hiện có.
- Không dùng `delay()` gây nghẽn `loop()`.

## 3. Ngôn ngữ
- Giao tiếp với người dùng bằng tiếng Việt ngắn gọn.
- Viết code và comment trong mã nguồn bằng tiếng Anh.
