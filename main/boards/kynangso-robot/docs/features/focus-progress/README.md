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

Nếu đang có ghi chú thật, hãy chụp/lưu lại ba trường trước khi thử; dùng dữ liệu
kiểm thử tạm rồi khôi phục sau, tránh xóa dự án đang theo dõi.

1. Trong `/time`, lưu một ghi chú dễ nhận ra, ví dụ tên **Kiểm thử tiến độ**, đã
   làm **Đã lắp cảm biến**, bước kế tiếp **Kiểm tra hướng lắp VL53L0X**.
2. Hỏi đúng câu **“Có công việc gì cần tôi tiếp tục không?”** rồi hỏi **“Tôi
   đang làm đến đâu?”**. Robot phải truy xuất ghi chú tiến độ (không hỏi lại về
   lịch hẹn), đọc đúng bước kế tiếp và hiện các trang TFT theo thứ tự: bước kế
   tiếp → đã làm → tên dự án.
3. Đổi bước kế tiếp trên `/time`, hỏi lại và xác nhận câu trả lời/TFT có nội dung
   mới, không tạo bản ghi trùng.
4. Khởi động lại robot, hỏi lại một lần: bản ghi phải còn nguyên trong NVS.
5. Chỉ với ghi chú kiểm thử, dùng **Kết thúc dự án**; trang và robot phải báo
   chưa có dự án đang theo dõi, trong khi nhắc việc và lịch cá nhân vẫn còn.

✅ Hoàn tất khi câu hỏi “có việc gì cần tiếp tục” luôn đi vào ghi chú tiến độ,
thông tin khớp giữa web/giọng nói/TFT và dữ liệu sống sót qua khởi động lại.
Chủ robot đã xác nhận luồng này hoạt động như mô tả (13/12/2026).

Luồng dùng tool hiện có `self.time.schedule` với `focus_save`,
`focus_status` và `focus_close`. Danh sách nhắc việc và lịch báo thức không
bị thay đổi.
