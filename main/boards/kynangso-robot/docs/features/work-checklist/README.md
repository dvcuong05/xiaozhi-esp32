# Việc cần tiếp tục

Robot lưu những việc bạn muốn quay lại sau. Mở **Lịch cá nhân → Việc cần tiếp tục** trên webserver robot (`/time`) để thêm việc, xem tiến độ, đánh dấu xong, mở lại hoặc xóa.

| Bạn nói | Robot thực hiện |
| --- | --- |
| “Ghi lại việc kiểm tra nguồn thẻ SD.” | Thêm một việc đang mở. |
| “Robot còn việc gì chưa xong?” | Đọc các việc đang mở và hiện thẻ danh sách trên TFT khi màn hình rảnh. |
| “Đánh dấu kiểm tra nguồn thẻ SD là xong.” | Tìm việc theo tên và đánh dấu hoàn thành. |
| “Mở lại việc kiểm tra nguồn thẻ SD.” | Đưa việc về danh sách đang mở. |

Bấm **Làm mới** để thấy thay đổi vừa thực hiện bằng giọng nói. Danh sách chứa tối đa 12 việc, mỗi tên tối đa 120 byte UTF-8. Việc đã xong vẫn được giữ cho đến khi bạn xóa. Robot lưu danh sách trong bộ nhớ trong, kể cả khi khởi động lại hoặc không có microSD.

## Kiểm tra sau khi nạp

1. Thêm hai việc bằng giọng nói. Mở `/time` và kiểm tra cả hai tên.
2. Đánh dấu một việc xong trên web. Hỏi robot còn việc gì và đối chiếu câu trả lời với TFT.
3. Khởi động lại, mở lại việc đã xong và kiểm tra thanh tiến độ cập nhật.

Tích hợp giọng nói dùng công cụ hiện có `self.time.schedule` với các thao tác `work_add`, `work_list`, `work_done` và `work_reopen`.
