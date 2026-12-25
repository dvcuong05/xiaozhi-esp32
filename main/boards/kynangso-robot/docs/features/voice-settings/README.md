# Cấu hình giọng nói

Mở **Dashboard → Hội thoại** để chọn ngôn ngữ trả lời lệnh web, wake word và trạng thái nhận diện. Cấu hình được lưu bền vững qua các lần khởi động.

Robot chỉ chạy **một model WakeNet tại một thời điểm** để giữ mức tải RAM và xử lý âm thanh ổn định. Danh sách trong Dashboard phản ánh model có trong phân vùng assets hiện tại. Tên hiển thị lấy từ metadata ESP-SR, bao gồm cả các cụm từ ngoài tiếng Việt; hãy kiểm tra cụm từ trước khi cài.

## Cài model qua MyRobot

Mở **[Thư viện → Từ đánh thức](https://myrobot.kynangso.com/thu-vien/wake-word)** trên Chrome hoặc Edge máy tính. Trang lấy catalog WakeNet từ ESP-SR cho ESP32-S3, cho phép tìm cụm từ/model ID, rồi tải đúng một gói assets đã chọn.

| Bước | Thao tác | Kết quả |
| --- | --- | --- |
| 1 | Chọn **Chọn cổng USB/COM**, cấp quyền cho cổng của robot | Trang kiểm tra `MRKBRIDGE PING` và chờ `MRKBRIDGE WAKEWORD INFO` xác nhận assets cùng model đã nạp xong |
| 2 | Chọn model, xác nhận robot KyNangSo ESP32-S3 N16R8 | Trang tải gói riêng, kiểm tra kích thước và SHA-256 trước khi ghi |
| 3 | Bấm **Nạp wake word vào robot** và giữ cáp USB | Chỉ ghi phân vùng `assets` tại `0x800000`; không xóa toàn flash, không đụng firmware/OTA, NVS hoặc bảng phân vùng |
| 4 | Chờ robot khởi động lại và xác nhận đúng model đã ghi | Trang đợi WakeNet sẵn sàng, kiểm tra model ID qua USB rồi mới gửi lệnh lưu NVS; firmware cũng chờ assets nạp xong trước khi xác nhận |

Firmware cần có hỗ trợ lệnh serial `MRKBRIDGE WAKEWORD`. Nếu trang báo firmware cũ hoặc không xác nhận được model sau khi nạp, cập nhật firmware KyNangSo mới nhất rồi thử lại. Lệnh `PING` chỉ xác nhận bridge USB hoạt động, không có nghĩa model đã sẵn sàng. Khi cài model khác, model đang có trong assets được thay thế. Dashboard chỉ liệt kê model thực sự có trong assets, vì vậy không xuất hiện các lựa chọn không thể chạy trên robot.

Lúc khởi động, cấu hình wake word được đọc trước khi assets hoàn tất nạp. Firmware giữ nguyên model ID đã lưu và áp dụng nó khi Audio Front-End nhận được danh sách model; log `Selected WakeNet model` phải khớp lựa chọn đã lưu. Nếu model ID không còn trong assets, AFE sẽ dùng model đầu tiên có sẵn.

Danh mục được tạo từ `scripts/build.py --list-wake-words --json` và lọc theo target `esp32s3`. Số model phụ thuộc phiên bản ESP-SR đang khóa trong checkout. Sau khi build firmware N16R8, tạo từng gói cùng manifest bằng:

```powershell
$env:PYTHONUTF8 = '1'
python scripts/build_wakeword_assets.py --output-dir build/wakeword-packs
```

Lệnh yêu cầu `build/generated_assets.bin` và `build/flasher_args.json` của bản build 16 MB. Script tạo `manifest.json`, kích thước, SHA-256 và kiểm tra mỗi gói không vượt quá 8 MiB. Gói chỉ được phát hành sau bước xác minh checksum ở máy chủ.

## Chọn model trong Dashboard

Có thể yêu cầu bằng giọng nói, ví dụ **“Đổi từ đánh thức thành Jarvis”**; robot lưu lựa chọn và nhắc khởi động lại. Sau khi đã cài model qua trang Thư viện, thay đổi lựa chọn giữa các model đang có trong assets không cần nạp lại phân vùng.

Chọn **Tiếng Việt** hoặc **English** để đặt ngôn ngữ mặc định khi robot trả lời lệnh văn bản gửi từ Dashboard. Trong một cuộc hội thoại, bạn cũng có thể nói “Hãy chuyển sang tiếng Anh”. Nếu trợ lý gọi công cụ đổi ngôn ngữ, lựa chọn đó được lưu làm mặc định cho lệnh web. Ngôn ngữ nhận dạng và giọng đọc của các phiên thoại mới do máy chủ thoại quản lý.

## Kiểm tra trên robot

1. Tắt nhận diện wake word và kiểm tra trò chuyện vẫn dùng được bằng nút.
2. Chọn một model đã có trong assets, lưu và khởi động lại; xác nhận hint lúc khởi động khớp với model đang hoạt động.
3. Đổi wake word bằng câu lệnh thoại; xác nhận robot báo cần khởi động lại, sau đó kiểm tra lựa chọn được giữ lại.
4. Chọn English và gửi lệnh văn bản. Sau đó đổi sang Tiếng Việt và lặp lại.
