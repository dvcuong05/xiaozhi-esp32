# Cấu hình giọng nói

Dashboard nội bộ chỉ cung cấp cửa sổ chat. Cài từ đánh thức qua USB trên MyRobot. Robot chạy một model WakeNet tại một thời điểm.

## Cài model qua MyRobot

Mở **[Thư viện → Từ đánh thức](https://myrobot.kynangso.com/thu-vien/wake-word)** trên Chrome hoặc Edge máy tính. Trang lấy catalog WakeNet từ ESP-SR cho ESP32-S3, cho phép tìm cụm từ/model ID, rồi tải đúng một gói assets đã chọn.

| Bước | Thao tác | Kết quả |
| --- | --- | --- |
| 1 | Chọn **Chọn cổng USB/COM**, cấp quyền cho cổng của robot | Trang kiểm tra `MRKBRIDGE PING` và chờ `MRKBRIDGE WAKEWORD INFO` xác nhận assets cùng model đã nạp xong |
| 2 | Chọn model, xác nhận robot KyNangSo ESP32-S3 N16R8 | Trang tải gói riêng, kiểm tra kích thước và SHA-256 trước khi ghi |
| 3 | Bấm **Nạp wake word vào robot** và giữ cáp USB | Chỉ ghi phân vùng `assets` tại `0x800000`; không xóa toàn flash, không đụng firmware/OTA, NVS hoặc bảng phân vùng |
| 4 | Chờ robot khởi động lại và xác nhận đúng model đã ghi | Trang đợi WakeNet sẵn sàng, kiểm tra model ID qua USB rồi mới gửi lệnh lưu NVS; firmware cũng chờ assets nạp xong trước khi xác nhận |

Firmware cần có hỗ trợ lệnh serial `MRKBRIDGE WAKEWORD`. Nếu trang báo firmware cũ hoặc không xác nhận được model sau khi nạp, cập nhật firmware KyNangSo mới nhất rồi thử lại. Lệnh `PING` chỉ xác nhận bridge USB hoạt động, không có nghĩa model đã sẵn sàng. Khi cài model khác, model đang có trong assets được thay thế.

Lúc khởi động, cấu hình wake word được đọc trước khi assets hoàn tất nạp. Firmware giữ nguyên model ID đã lưu và áp dụng nó khi Audio Front-End nhận được danh sách model; log `Selected WakeNet model` phải khớp lựa chọn đã lưu. Nếu model ID không còn trong assets, AFE sẽ dùng model đầu tiên có sẵn.

Danh mục được tạo từ `scripts/build.py --list-wake-words --json` và lọc theo target `esp32s3`. Số model phụ thuộc phiên bản ESP-SR đang khóa trong checkout. Sau khi build firmware N16R8, tạo từng gói cùng manifest bằng:

```powershell
$env:PYTHONUTF8 = '1'
python scripts/build_wakeword_assets.py --output-dir build/wakeword-packs
```

Lệnh yêu cầu `build/generated_assets.bin` và `build/flasher_args.json` của bản build 16 MB. Script tạo `manifest.json`, kích thước, SHA-256 và kiểm tra mỗi gói không vượt quá 8 MiB. Gói chỉ được phát hành sau bước xác minh checksum ở máy chủ.

## Kiểm tra trên robot

1. Sau khi nạp, kiểm tra cụm từ lúc khởi động và thử đánh thức robot.
2. Mở chat từ Dashboard, gửi tin và kiểm tra câu trả lời. Sau khi robot đọc xong, thử lại từ đánh thức đã cài.
