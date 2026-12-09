# 🔢 Thần số học vui trên TFT

Robot nhận diễn giải đã tính ở backend và hiển thị một thẻ toàn màn hình ngắn.
Ngày sinh không đi qua Device Bridge và không được firmware lưu.

## 👀 Nội dung và thời gian

- Số lớn: con số chủ đạo, giữ nguyên 11, 22 và 33.
- Chủ đề ngày, diễn giải, gợi ý nhẹ và màu vui.
- Thẻ giữ **30 giây**, kể cả khi robot đang nói/nghe; sau đó trở về giao diện
  trước đó. Báo thức và các chế độ ưu tiên cao hơn vẫn có thể che thẻ.
- Phần nội dung dài cuộn liên tục. Số vàng có bóng hồng; họa tiết và chữ dùng
  LVGL cùng font tiếng Việt có sẵn.

## 🔌 Giao thức tương thích

Backend gọi MCP dùng chung `cultural_reading(reading_type="numerology", ...)` rồi
gửi event WSS/Device Bridge `numerology.reading`. Firmware chuyển event vào model
`CulturalReading` để dùng chung view với phong thủy.

| Trường nhận | Nội dung và giới hạn |
| --- | --- |
| `life_path` | 1–9, 11, 22 hoặc 33. |
| `personal_day` | Số 1–9. |
| `headline`, `profile`, `suggestion` | UTF-8 ngắn; tối đa lần lượt 64/96/160 byte. |
| `lucky_color`, `disclaimer` | UTF-8 ngắn; tối đa 32/64 byte. |

Robot tạo tiêu đề và nhãn ngày cá nhân cục bộ. Nội dung được giới hạn byte và
từ chối ký tự điều khiển trước khi hiển thị.

## ✅ Nghiệm thu

Chủ robot xác nhận trải nghiệm thần số học cũ vẫn hoạt động ổn sau khi dùng chung
model và view với phong thủy. Bản firmware đã được chạy trên robot để thử phong
thủy; kết quả hiện trên TFT.

Xem [bộ đọc hiểu văn hóa](../cultural-readings/README.md) để biết cách MCP chọn
nhánh và [phong thủy Bát Trạch](../feng-shui/README.md) để biết payload mới.
