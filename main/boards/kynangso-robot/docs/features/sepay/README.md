# 🔔 Nhận thông báo SePay

Mở [MyRobot](https://myrobot.kynangso.com) → chọn robot → **Thông báo tiền vào · SePay**.
Chọn **Thử cấu hình đã lưu** để kiểm tra robot trước khi kết nối ngân hàng.

## ⚙️ Cấu hình

- Bật thông báo, chọn khoảng tiền và nhập từng cụm cần bỏ qua trên một dòng.
- Ví dụ, để bỏ qua từ 1 triệu đồng trở lên, đặt **Đến** bằng `999999`. Trần 0 nghĩa là không giới hạn. Muốn bỏ qua lương, thêm từ khóa `lương`.
- Bấm **Lưu và tạo khóa**. Trên SePay, chọn webhook tiền vào dạng JSON, API Key và URL hiển thị trong MyRobot. Dùng **Lưu** khi chỉ đổi bộ lọc.
- Mặc định ẩn số tiền. Khi bỏ ẩn, TFT có thể hiện **+50.000 VND**.

## 📺 Hoạt động

Backend lọc trước khi gửi `bank.credit` qua Device Bridge. Robot nhận hai cờ `sound`, `demo` và chuỗi chữ số `amount` nếu được phép. Khóa, nội dung chuyển khoản và thông tin tài khoản không đi xuống robot.

Thẻ SePay dùng chung màn tóm tắt khoảng 7 giây. Thẻ mới thay thẻ đang chờ. Nếu robot bận, màn hình có thể hiện muộn hoặc hết hạn. Chuông chỉ phát khi robot rảnh. Không có task polling hay MCP mới.

## ✅ Nghiệm thu

Kiểm tra nhãn **Mẫu thử**, sau đó thử một lượt tiền vào hợp lệ, một lượt ngoài khoảng và một lượt có từ khóa riêng tư từ SePay. Chỉ lượt hợp lệ được báo. Gửi lại cùng ID trong 7 ngày không được báo thêm. Kiểm tra cả chế độ ẩn tiền và tắt chuông.
