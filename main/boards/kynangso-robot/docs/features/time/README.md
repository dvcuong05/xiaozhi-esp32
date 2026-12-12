# Lịch cá nhân và lịch phát trên robot

Robot lưu báo thức, nhắc việc, lịch xổ số và lịch phát trực tiếp trong NVS.
Lịch tiếp tục chạy sau khi khởi động lại và không cần microSD. Mỗi robot giữ
tối đa tám lịch.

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

## Hẹn giờ xem kết quả xổ số

### ✅ Trạng thái retry

Chủ robot xác nhận lịch xổ số sau bản sửa retry hoạt động trên robot (13/12/2026).
Checklist bên dưới là hồi quy hữu ích nếu sau này thay đổi worker, lịch hoặc API;
nó không còn là nghiệm thu đang chờ.

1. Trong `/time`, chọn Miền Bắc, Miền Trung, Miền Nam, Vietlott Mega 6/45 hoặc
   Power 6/55; chọn giờ Việt Nam và ít nhất một thứ trong tuần.
2. Lịch xổ số luôn lặp theo các thứ đã chọn, không gắn với ngày tạo lịch. Khi tới
   mỗi lượt, firmware tự xác định ngày của lượt đó để tránh hiện nhầm kỳ cũ; ngày
   chỉ được giữ trong lúc retry qua nửa đêm hoặc reboot.
3. Khi đến giờ, worker riêng yêu cầu backend tra kỳ của lượt hiện tại. Kết quả
   XSKT hiện thành bảng giải của các đài đã có dữ liệu hoàn chỉnh; Vietlott hiện
   bảng số trúng trên TFT.
4. Nếu chưa có đài nào có kết quả hoàn chỉnh (hoặc Vietlott chưa công bố), robot
   thử lại tối đa ba lần nữa, cách nhau 10 phút. Sau lần thứ tư chưa có kết quả,
   lịch chuyển tới thứ đã chọn tiếp theo. Bộ đếm retry và ngày kỳ quay được giữ
   trong NVS.
   Mỗi lần chạy có cửa sổ trễ tối đa 10 phút; nếu robot offline quá cửa sổ đó,
   robot bỏ lượt để tránh truy vấn dồn dập khi kết nối lại.

Lịch xổ số nằm trong **Lịch dịch vụ** riêng ở `/time`, tách khỏi todo/lịch cá nhân.
Nó không chen vào Daily Briefing hoặc lịch sắp tới trên TFT; chỉ khi có kết quả
thì robot mới mở bảng lên TFT. Không có polling nền: mỗi lần gọi API chỉ xảy ra
khi lịch đến hạn hoặc một lần retry tới giờ. Worker PSRAM xử lý RPC rồi gửi kết
quả qua queue hoàn tất cố định; task lịch có stack nội bộ mới cập nhật NVS.
Không tạo task riêng cho xổ số. Tránh gọi NVS/flash từ worker PSRAM vì ESP-IDF
tắt cache trong lúc truy cập flash.

## Luồng kỹ thuật

`RobotTimeService` dùng task lịch 1 giây sẵn có và một queue cố định tối đa tám
job. Khi đến giờ, task lịch chỉ đẩy một job nhỏ vào queue; worker PSRAM riêng
mới gọi Device Bridge. Worker không ghi NVS: nó gửi kết quả qua queue hoàn tất,
để task lịch dùng stack nội bộ cập nhật số lần retry và lưu bền trạng thái. Như
vậy HTTP/WSS không chạy trong task lịch hay task âm thanh, và thao tác flash
không chạy trên stack PSRAM. Backend xác thực `device_id`, kiểm tra đài đã lưu
hoặc kênh khả dụng, rồi cấp phiên stream ngắn hạn theo luồng phát hiện có.

Lịch phát và xổ số được ghi cùng `entries_v1` trong NVS. Schema dùng `kind` là
`radio`/`tv`/`lottery` cùng ID lựa chọn; alarm/reminder cũ tiếp tục đọc từ cùng
schema. Retry xổ số lưu ngày kỳ của lượt đang chạy để qua nửa đêm hoặc reboot
không truy vấn sai kỳ. Miền Trung/Nam nhận đủ danh sách các đài đã có kết quả,
không bị giới hạn còn ba đài. API danh sách trên webserver chỉ trả metadata,
không trả URL hay token.

## Kiểm tra sau khi build/flash

1. Tạo lịch phát một lần và lịch lặp; khởi động lại robot, xác nhận lịch còn.
2. Đến giờ, kiểm tra log `Scheduled radio/tv accepted`; xác nhận âm thanh/hình
   chạy qua luồng Radio/TV hiện có.
3. Tắt WSS trước giờ hẹn để xác nhận lỗi được ghi nhận, lịch một lần không phát
   bù và lịch lặp chuyển sang tuần tiếp theo.
4. Đặt báo thức/nhắc việc cùng danh sách để xác nhận tổng giới hạn tám mục và
   thao tác bật/tắt/xóa của từng loại không làm đổi loại lịch.
5. Không coi build hoặc RPC `accepted` là nghiệm thu vật lý âm thanh/hình ảnh.
6. Tạo lịch xổ số theo thứ; xác nhận kỳ của từng ngày chạy hiện lên TFT. Kiểm tra
   miền có nhiều đài và một kỳ chưa có kết quả để thấy ba lần retry cách nhau
   10 phút. Khởi động lại trong lúc chờ và xác nhận ngày kỳ cùng số lần thử được giữ nguyên.

## Kết quả nghiệm thu

> Chủ robot xác nhận lịch phát Radio và Live TV hoạt động ổn trên robot thật.
> Đây là nghiệm thu luồng sử dụng cơ bản; các trường hợp robot offline, mất WSS
> hoặc giờ hẹn bị trễ vẫn tuân theo hành vi bỏ lượt đã mô tả ở trên.
