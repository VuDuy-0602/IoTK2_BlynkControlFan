/**
 * @file    temp_sensor.h
 * @brief   Đọc cảm biến nhiệt độ DS18B20 theo chu kỳ, hoàn toàn không chặn luồng (non-blocking).
 */

#ifndef TEMP_SENSOR_H
#define TEMP_SENSOR_H

#include <Arduino.h>

// Khởi tạo giao tiếp 1-Wire và cấu hình DS18B20 ở chế độ không chờ chuyển đổi
void tempSensorInit();

// Cập nhật máy trạng thái đọc cảm biến (gọi liên tục trong loop)
void tempSensorUpdate();

// Lấy giá trị nhiệt độ gần nhất (°C)
float tempSensorGetCelsius();

// Kiểm tra giá trị nhiệt độ hiện tại có hợp lệ hay không
bool tempSensorIsValid();

// Trả về true một lần khi vừa có kết quả đo mới hợp lệ
bool tempSensorConsumeNewReading();

#endif // TEMP_SENSOR_H
