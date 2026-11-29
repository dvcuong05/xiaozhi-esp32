# Ghi nhớ tiến độ dự án

Robot giữ một dự án đang theo dõi với ba thông tin ngắn: **tên dự án**, **đã
làm đến đâu** và **bước tiếp theo**. Mở **Lịch cá nhân → Ghi chú tiến độ**
trên `/time` để xem hoặc sửa. Có thể hỏi robot bằng giọng nói để đọc bản ghi
lên TFT.

## Cách dùng

| Bạn nói | Robot thực hiện |
| --- | --- |
| “Ghi nhớ dự án nâng cấp robot. Tôi đã thay pin và bước tiếp theo là kiểm tra motor.” | Lưu dự án, tiến độ và bước tiếp theo. |
| “Tôi đang làm đến đâu?” | Đọc ba thông tin đã lưu và trình bày trên TFT. |
| “Có công việc gì cần tôi tiếp tục không?” | Đọc ghi chú tiến độ và ưu tiên bước tiếp theo. |
| “Cập nhật tiến độ, tôi đã kiểm tra motor, tiếp theo thử joystick.” | Cập nhật bản ghi hiện tại. |
| “Kết thúc dự án nâng cấp robot.” | Xóa ghi nhớ dự án đang theo dõi. |

Robot chỉ lưu khi bạn yêu cầu hoặc nói rõ tiến độ cần cập nhật. Nếu có nhiều dự
án, hãy kết thúc bản đang theo dõi trước khi ghi dự án khác. Mỗi lần lưu cần có
tên dự án và ít nhất một trong hai trường tiến độ hoặc bước kế tiếp. Để tiếp tục
một dự án, nói tên cùng bước đã hoàn thành và việc cần làm kế tiếp.

Nhắc việc tiếp tục xử lý nội dung có thời điểm đến hạn. Ghi nhớ tiến độ dùng cho
một dự án dài hơn, không có giờ hẹn. Bản ghi nằm trong NVS của robot, giới hạn
80 byte cho tên, 160 byte cho tiến độ và 120 byte cho bước kế tiếp. Nó vẫn còn
sau khi robot khởi động lại và không cần microSD.

TFT hiển thị bước tiếp theo trước, sau đó đến phần đã làm và tên việc. Mỗi
trang hiển thị khoảng 12 giây. Trang dài tự cuộn khi nội dung vượt màn hình.

## Kiểm tra sau khi nạp

1. Lưu dự án từ giọng nói, mở `/time` và kiểm tra ba trường.
2. Sửa tiến độ trên web, hỏi robot về tiến độ và đối chiếu nội dung TFT.
3. Khởi động lại để xác nhận bản ghi còn nguyên.
4. Kết thúc dự án và kiểm tra rằng trang cùng câu trả lời của robot báo chưa có dự án.

Luồng dùng tool hiện có `self.time.schedule` với `focus_save`,
`focus_status` và `focus_close`. Danh sách nhắc việc và lịch báo thức không
bị thay đổi.
