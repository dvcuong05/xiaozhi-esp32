# Cấu hình giọng nói

Mở **Dashboard → Hội thoại** để chọn ngôn ngữ trả lời lệnh web, wake word và trạng thái nhận diện. Cấu hình được lưu bền vững qua các lần khởi động.

Robot hỗ trợ **Hi Lily**, **Jarvis** và **Ivy**. Mô hình Ivy hiện có của ESP-SR nhận cụm từ **“Hey Ivy”**; chưa có model tích hợp nhận chính xác **“Hi Ivy”** hoặc **“Hi Robot”**, nên giao diện ghi rõ cụm từ cần gọi để tránh gây nhầm lẫn. Chỉ một mô hình WakeNet hoạt động tại một thời điểm để giữ mức tải RAM và xử lý âm thanh ổn định. Các mô hình thay thế được đóng gói trong phân vùng assets; dung lượng flash tăng nhẹ, còn bộ nhớ chạy chỉ chứa mô hình đang chọn.

Đổi wake word từ Dashboard rồi khởi động lại robot để áp dụng. Có thể yêu cầu bằng giọng nói, ví dụ **“Đổi từ đánh thức thành Jarvis”**; robot lưu lựa chọn và nhắc khởi động lại. Việc đổi lựa chọn sau khi đã cài bản firmware có bộ mô hình này không cần cài lại firmware. Lần nâng cấp đầu tiên cần nạp gói firmware kèm assets mới để đưa các mô hình thay thế vào robot.

Chọn **Tiếng Việt** hoặc **English** để đặt ngôn ngữ mặc định khi robot trả lời lệnh văn bản gửi từ Dashboard. Trong một cuộc hội thoại, bạn cũng có thể nói “Hãy chuyển sang tiếng Anh”. Nếu trợ lý gọi công cụ đổi ngôn ngữ, lựa chọn đó được lưu làm mặc định cho lệnh web. Ngôn ngữ nhận dạng và giọng đọc của các phiên thoại mới do máy chủ thoại quản lý.

## Kiểm tra trên robot

1. Tắt nhận diện wake word và kiểm tra trò chuyện vẫn dùng được bằng nút.
2. Chọn Jarvis hoặc Ivy, lưu và khởi động lại; xác nhận hint lúc khởi động khớp với model đang hoạt động.
3. Đổi wake word bằng câu lệnh thoại; xác nhận robot báo cần khởi động lại, sau đó kiểm tra lựa chọn được giữ lại.
4. Chọn English và gửi lệnh văn bản. Sau đó đổi sang Tiếng Việt và lặp lại.
