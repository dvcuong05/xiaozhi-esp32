# Lịch cá nhân và lịch phát trên robot

Robot lưu báo thức, nhắc việc và lịch phát trực tiếp trong NVS. Lịch tiếp tục
chạy sau khi khởi động lại và không cần microSD. Mỗi robot giữ tối đa tám lịch.

## Tạo lịch Radio hoặc Live TV

1. Mở **Lịch cá nhân** trên webserver robot.
2. Trong **Hẹn giờ phát Radio & Live TV**, chọn Radio đã lưu hoặc kênh Live TV.
3. Tải danh sách, tìm và chọn đài/kênh.
4. Chọn ngày giờ Việt Nam. Không chọn thứ để phát một lần; chọn thứ để lặp
   hằng tuần từ lần đã chọn.
5. Lưu lịch. Mục mới xuất hiện trong danh sách, nơi có thể tắt, bật lại, bỏ qua
   lần phát kế tiếp hoặc xóa.

Robot chỉ yêu cầu backend mở phiên phát khi lịch đến hạn; URL và token stream
không được lưu trong NVS. Radio chỉ dùng đài đã lưu và đang bật của robot. Live
TV dùng kênh đang bật trong catalog dịch vụ hoặc catalog riêng của robot.

## Điều kiện và hành vi

- Robot phải đồng bộ giờ mạng và còn kết nối WSS tới dịch vụ lúc đến giờ.
- Nếu robot mất điện, mất mạng hoặc thời điểm bị trễ hơn 30 giây, lần phát đó
  được bỏ qua; robot không phát bù sau khi khởi động lại hay kết nối lại.
- Phát media dùng luồng Radio/TV hiện có và có thể thay nội dung media đang
  phát. Báo thức, nhắc việc và lịch phát cùng dùng giới hạn tám mục.
- Lịch Radio/Live TV chỉ xuất hiện trong phần quản lý `/time`; chúng không được
  đưa vào lịch sắp tới, Daily Briefing trên TFT hoặc truy vấn tổng hợp `today`/
  `next`.
- Lịch radio trong MyRobot chạy ở backend; lịch tại đây chạy trên robot. Hai
  lịch không đồng bộ với nhau. Tránh tạo cùng một lịch ở cả hai nơi để không
  phát hai lần.
- Nếu PSRAM không đủ để tạo worker mạng riêng, lịch báo thức và nhắc việc vẫn
  hoạt động; phần tạo lịch phát sẽ báo chưa sẵn sàng.

## Luồng kỹ thuật

`RobotTimeService` dùng task lịch 1 giây sẵn có và một queue cố định tối đa tám
job. Khi đến giờ, task lịch chỉ đẩy một job nhỏ vào queue; worker PSRAM riêng
mới gọi Device Bridge. Như vậy HTTP/WSS không chạy trong task lịch hay task âm
thanh. Backend xác thực `device_id`, kiểm tra đài đã lưu hoặc kênh khả dụng,
rồi cấp phiên stream ngắn hạn theo luồng phát hiện có.

Lịch phát được ghi cùng `entries_v1` trong NVS. Schema giữ `kind` là `radio`/
`tv` và `media_id`; alarm/reminder cũ tiếp tục đọc từ cùng schema. API danh sách
trên webserver chỉ trả metadata, không trả URL hay token.

## Kiểm tra sau khi build/flash

1. Tạo lịch phát một lần và lịch lặp; khởi động lại robot, xác nhận lịch còn.
2. Đến giờ, kiểm tra log `Scheduled radio/tv accepted`; xác nhận âm thanh/hình
   chạy qua luồng Radio/TV hiện có.
3. Tắt WSS trước giờ hẹn để xác nhận lỗi được ghi nhận, lịch một lần không phát
   bù và lịch lặp chuyển sang tuần tiếp theo.
4. Đặt báo thức/nhắc việc cùng danh sách để xác nhận tổng giới hạn tám mục và
   thao tác bật/tắt/xóa của từng loại không làm đổi loại lịch.
5. Không coi build hoặc RPC `accepted` là nghiệm thu vật lý âm thanh/hình ảnh.

## Kết quả nghiệm thu

> Chủ robot xác nhận lịch phát Radio và Live TV hoạt động ổn trên robot thật.
> Đây là nghiệm thu luồng sử dụng cơ bản; các trường hợp robot offline, mất WSS
> hoặc giờ hẹn bị trễ vẫn tuân theo hành vi bỏ lượt đã mô tả ở trên.
