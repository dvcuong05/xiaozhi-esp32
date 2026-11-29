# Đèn Edison

| Nhìn từ trước robot | Màu | Tín hiệu |
| --- | --- | --- |
| Bên trái người nhìn | Vàng cam | GPIO19 |
| Bên phải người nhìn | Xanh dương | GPIO47 |

Xem [sơ đồ đấu dây](../../circuit_diagram.png). Hai tín hiệu kích mức cao.
Với thanh LED, dùng driver phù hợp với tải và nguồn của thanh. GPIO19 dùng chung
chức năng USB D−, nên nạp và đọc console qua USB–UART. Xác nhận mức logic của
GPIO47 theo biến thể ESP32‑S3 trước khi chọn driver.

## Sử dụng

Trong **Dashboard → Biểu cảm robot → Gương mặt & cảm xúc**, bật
**Hiệu ứng đèn Edison**. Mặc định tắt, lựa chọn được nhớ sau khi khởi động lại.
Khi tắt, hai ngõ ra về mức thấp và timer hiệu ứng dừng.

| Tín hiệu | Hiệu ứng |
| --- | --- |
| Khởi động, chờ kết nối | Vàng cam nhịp thở |
| Rảnh | Vàng cam nhịp thở nhẹ |
| Đang nghe | Xanh dương nhịp thở |
| Đang nói | Vàng cam nhịp nhanh, xanh dương sáng nhẹ |
| Vui hoặc chạm | Hai màu luân phiên |
| Buồn, suy nghĩ hoặc buồn ngủ | Xanh dương nháy ngắn |
| Giận hoặc lỗi nghiêm trọng | Vàng cam nháy |
| Rẽ khi dùng joystick | Đèn phía bánh tương ứng, tính theo hướng robot |
| Dừng qua lệnh Stop hoặc giữ cảm biến chạm | Hai đèn nháy cùng lúc |

`GET /api/edison` đọc trạng thái. `POST /api/edison` nhận JSON
`{"enabled":true}` hoặc `{"enabled":false}`. MCP user-only
`self.robot.edison` nhận `mode` là `on`, `off`, `warm`, `cool` hoặc
`celebrate`. Chế độ thử hoạt động khi đèn đang bật.

Firmware dành LEDC timer 1 và kênh 1–2 cho đèn, riêng với đèn nền TFT
và driver motor. Timer hiệu ứng chạy mỗi 50 ms khi bật, đọc trạng thái
và cập nhật PWM. Luồng đèn không phát lệnh chuyển động.
