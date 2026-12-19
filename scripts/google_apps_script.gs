/**
 * ============================================================================
 * GOOGLE APPS SCRIPT — ĐỒNG BỘ LỊCH TRÌNH GOOGLE CALENDAR CHO QUẠT ESP32
 * ============================================================================
 * HƯỚNG DẪN TRIỂN KHAI:
 * 1. Mở https://script.google.com -> Tạo dự án mới (New Project).
 * 2. Dán toàn bộ nội dung file này vào trình soạn thảo Code.gs và nhấn Lưu.
 * 3. Nhấn "Deploy" (Triển khai) -> "New deployment" -> Chọn loại "Web app":
 *      - Execute as: Me (Tài khoản Google của bạn)
 *      - Who has access: Anyone (Bất kỳ ai)
 * 4. Cấp quyền truy cập Google Calendar khi được hỏi, sau đó sao chép URL Web App
 *    dạng `https://script.google.com/macros/s/.../exec` dán vào `GOOGLE_SCRIPT_URL`
 *    trong file `include/secrets.h`.
 *
 * QUY ƯỚC ĐẶT TIÊU ĐỀ SỰ KIỆN TRÊN GOOGLE CALENDAR:
 * - Sự kiện phải chứa từ khóa `QUAT` (không phân biệt hoa/thường).
 * - Ví dụ tiêu đề hợp lệ:
 *     + `QUAT`             -> Bật quạt số 1, không đảo gió
 *     + `QUAT S2`          -> Bật quạt số 2, không đảo gió
 *     + `QUAT S3 OSC`      -> Bật quạt số 3, có bật đảo gió (quay 2 bên)
 *     + `QUAT AUTO`        -> Chạy chế độ Auto theo nhiệt độ DS18B20
 *     + `QUAT AUTO OSC`    -> Chạy chế độ Auto kèm bật đảo gió
 * ============================================================================
 */

function doGet(e) {
  var now = new Date();
  var calendar = CalendarApp.getDefaultCalendar();

  // Lấy các sự kiện đang diễn ra trong cửa sổ thời gian quanh hiện tại (±1 phút)
  var windowStart = new Date(now.getTime() - 60 * 1000);
  var windowEnd   = new Date(now.getTime() + 60 * 1000);
  var events = calendar.getEvents(windowStart, windowEnd);

  var result = {
    active: false,
    eventId: "",
    title: "",
    mode: "MANUAL",
    speed: 0,
    osc: false
  };

  for (var i = 0; i < events.length; i++) {
    var ev = events[i];
    var startTime = ev.getStartTime();
    var endTime   = ev.getEndTime();

    // Chỉ xét sự kiện đang thực sự nằm trong khung giờ hiện tại
    if (now < startTime || now >= endTime) {
      continue;
    }

    var title = (ev.getTitle() || "").trim();
    var upper = title.toUpperCase();

    // Chỉ nhận các sự kiện điều khiển quạt (có từ khóa QUAT)
    if (upper.indexOf("QUAT") === -1) {
      continue;
    }

    var isAuto = (upper.indexOf("AUTO") !== -1);
    var isOsc  = (upper.indexOf("OSC") !== -1 || upper.indexOf("QUAY") !== -1);
    var speed  = 1;

    if (upper.indexOf("S3") !== -1 || upper.indexOf("SO 3") !== -1) {
      speed = 3;
    } else if (upper.indexOf("S2") !== -1 || upper.indexOf("SO 2") !== -1) {
      speed = 2;
    } else if (upper.indexOf("S1") !== -1 || upper.indexOf("SO 1") !== -1) {
      speed = 1;
    }

    // Ghép ID sự kiện với mốc thời gian bắt đầu để phân biệt các sự kiện lặp lại
    result.active  = true;
    result.eventId = ev.getId() + "_" + startTime.getTime();
    result.title   = title.substring(0, 35);
    result.mode    = isAuto ? "AUTO" : "MANUAL";
    result.speed   = speed;
    result.osc     = isOsc;
    break;
  }

  return ContentService
    .createTextOutput(JSON.stringify(result))
    .setMimeType(ContentService.MimeType.JSON);
}
