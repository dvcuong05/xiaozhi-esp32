# 🔮 Thẻ thần số học vui trên TFT

Firmware nhận kết quả tính từ backend qua Device Bridge và trình bày thành một
thẻ toàn màn hình ngắn. Việc tính ngày sinh nằm ở backend; robot không lưu dữ
liệu cá nhân và không tự đưa ra dự đoán.

## 👀 Nội dung trên màn hình

- **Số lớn:** con số chủ đạo; các số 11, 22 và 33 được giữ nguyên.
- **Chủ đề hôm nay:** ngày cá nhân từ 1 đến 9 cùng một tiêu đề dễ đọc.
- **Gợi ý nhẹ nhàng:** một hành động nhỏ, không phải lời khuyên chuyên môn.
- **Màu gợi ý vui** và nhãn nói rõ đây là nội dung giải trí.

Thẻ hiện trong **30 giây**. Robot vẫn đọc kết quả trong lúc TFT giữ thẻ, kể cả
khi hội thoại chuyển giữa nói và nghe. Các màn hình ưu tiên như báo thức vẫn
có thể che thẻ. Khi hết giờ, TFT trở về giao diện hiện hành.

Số chủ đạo có màu vàng và bóng hồng trên nền chòm sao. Phần diễn giải xuống
dòng theo chiều rộng màn hình và cuộn lên xuống liên tục nếu nội dung vượt
chiều cao. Khi thẻ đóng, chuyển động cuộn dừng. Họa tiết được vẽ trực tiếp
bằng LVGL, dùng chung font tiếng Việt hiện có.

## 🔌 Giao thức

Robot nhận lệnh WSS `numerology.reading` với các trường giới hạn kích thước:

| Trường | Nội dung |
| --- | --- |
| `life_path` | 1–9, 11, 22 hoặc 33. |
| `personal_day` | Số từ 1–9. |
| `headline`, `profile`, `suggestion` | Nội dung UTF-8 ngắn đã kiểm tra độ dài và ký tự điều khiển. |
| `lucky_color`, `disclaimer` | Nhãn ngắn cho thẻ. |

Ngày sinh không thuộc payload firmware. Lệnh chỉ được trình chiếu khi giao diện
cơ sở đang ở trạng thái có thể hiển thị; khi timer hết hạn, robot áp dụng lại
mode giao diện hiện hành.

## 🧭 Phạm vi V1

V1 hỗ trợ con số chủ đạo và diễn giải theo ngày. Trình bày Tarot/tử vi chung,
lưu hồ sơ ngày sinh, xem nhiều ngày hoặc tùy chỉnh nội dung là các ý tưởng riêng
chưa được bật.
