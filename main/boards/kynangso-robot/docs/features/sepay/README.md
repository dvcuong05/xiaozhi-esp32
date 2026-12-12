# 🔔 Nhận thông báo SePay

Mở [MyRobot](https://myrobot.kynangso.com) → chọn robot → **Thông báo tiền vào · SePay**.
Chọn **Thử cấu hình đã lưu** để kiểm tra robot trước khi kết nối ngân hàng.

## ⚙️ Cấu hình

- Bật thông báo, chọn khoảng tiền và nhập từng cụm cần bỏ qua trên một dòng.
- Ví dụ, để bỏ qua từ 1 triệu đồng trở lên, đặt **Đến** bằng `999999`. Trần 0 nghĩa là không giới hạn. Muốn bỏ qua lương, thêm từ khóa `lương`.
- Bấm **Lưu và tạo khóa**. Trên SePay, chọn webhook tiền vào dạng JSON, API Key và URL hiển thị trong MyRobot. Dùng **Lưu** khi chỉ đổi bộ lọc.
- Mặc định ẩn số tiền. Khi bỏ ẩn, TFT có thể hiện **+50.000 VND**.

## 🔊 V1.1 · Chọn cách báo tiền

V1 đã chạy trên robot. Bản V1.1 cần nạp firmware mới một lần bằng `kynangso-flash-firmware.bat`.
### 💾 Cài giọng tùy chọn

- Chỉ dùng TFT hoặc chuông thì không cần microSD. Firmware mới không nhúng bộ giọng.
- Để đọc tiếng Việt, mở **Thẻ nhớ** trên web của robot. Vào thư mục `/robot/sounds/banking` (tạo nếu thiếu), tải [sepay_vi.pack](../../../features/sepay/sepay_vi.pack) lên. Đường dẫn trên thẻ phải là `/robot/sounds/banking/sepay_vi.pack`.
- Thay giọng bằng cách ghi đè file khi loa đang rảnh. Lần báo tiếp theo tự dùng bản mới. Nếu thiếu thẻ, thiếu file hoặc sai CRC, robot dùng chuông khi đang rảnh và đã bật âm thanh.

### ⚙️ Bật trên MyRobot

1. Mở lại MyRobot, chọn đúng robot và bật **Âm thanh thông báo** cùng **Đọc tiếng Việt thay chuông**.
2. Giữ **Ẩn số tiền** nếu ở nơi đông người. Chỉ bỏ ẩn khi muốn cả màn hình và loa công bố số tiền.
3. Bấm **Lưu** rồi **Thử cấu hình đã lưu** khi robot đang rảnh. Giữ nguyên khóa webhook đang dùng.

| Chế độ | TFT | Loa khi rảnh |
| --- | --- | --- |
| Tắt âm thanh | Theo lựa chọn ẩn tiền | Im lặng |
| Bật âm thanh, tắt đọc | Theo lựa chọn ẩn tiền | Chuông như V1 |
| Đọc và ẩn tiền | Có tiền vào | Bạn vừa nhận được chuyển khoản |
| Đọc và hiện tiền | +50.000 và đơn vị VND | Bạn vừa nhận được năm mươi nghìn đồng |

Nút thử dùng số tiền mẫu 50.000 đồng. Thẻ thử có nhãn **Mẫu thử** và giọng đọc mở đầu bằng “Đây là thông báo thử”. Giao dịch thật dùng nhãn **Tiền vào**. Đối chiếu ứng dụng ngân hàng khi cần xác nhận thanh toán.

## 📺 Hoạt động

Backend lọc trước khi gửi `bank.credit` qua Device Bridge. Robot nhận `sound`, `demo`, cờ tùy chọn `voice` và chuỗi chữ số `amount` nếu được phép. Khóa, nội dung chuyển khoản và thông tin tài khoản không đi xuống robot.

Thẻ ví nhận tiền dùng bộ hẹn giờ tóm tắt khoảng 7 giây. Cỡ chữ tự giảm theo độ dài số tiền. Thẻ mới có thể thay thẻ trước. Khi robot bận, thẻ có thể hiện muộn hoặc hết hạn. Giọng đọc bỏ qua nếu đang phát âm thanh khác, không xếp hàng đọc bù. Khi không tạo được tác vụ đọc, robot dùng chuông. Không thêm polling hoặc MCP.

## 🛠️ Tạo lại giọng cho nhà phát triển

Bộ [âm thanh](../../../features/sepay/sepay_vi.pack) gồm 23 đoạn Opus mono 16 kHz, mỗi gói 60 ms. Robot ghép từ theo nhóm ba chữ số, tối đa 15 chữ số. Mô hình Piper chỉ chạy trên máy tạo bộ giọng.

Cài FFmpeg có libopus và Python. Tải [mô hình VAIS1000 medium](https://huggingface.co/rhasspy/piper-voices/tree/main/vi/vi_VN/vais1000/medium) và file cấu hình cùng tên có đuôi `.onnx.json` vào cùng thư mục. Từ thư mục gốc firmware, chạy trong môi trường Python riêng.

```powershell
python -m pip install piper-tts==1.9.1
python main/boards/kynangso-robot/features/sepay/generate.py .\vi_VN-vais1000-medium.onnx

```

Chép file vừa tạo vào thẻ. Gói phải nhỏ hơn 64 KiB và có CRC32 ở cuối. Giữ thứ tự từ trong `generate.py` khớp với `Token` trong `credit_voice.cc`. Nếu thay giọng, thử các số 15, 21, 105, 1.005.000 và kiểm tra dấu tiếng Việt trên loa thật.

**Nguồn giọng** · [Piper vi_VN-vais1000-medium](https://huggingface.co/rhasspy/piper-voices/blob/main/vi/vi_VN/vais1000/medium/MODEL_CARD), tinh chỉnh từ hifi_tts_92 (Cori Samuel). Theo thẻ mô hình, bộ dữ liệu [VAIS 1000 Vietnamese Speech Synthesis Corpus](https://ieee-dataport.org/documents/vais-1000-vietnamese-speech-synthesis-corpus) dùng [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). Các đoạn được tổng hợp, chỉnh tốc độ, cắt khoảng lặng và nén Opus.

## ✅ Nghiệm thu

Kiểm tra nhãn **Mẫu thử**, sau đó thử một lượt tiền vào hợp lệ, một lượt ngoài khoảng và một lượt có từ khóa riêng tư từ SePay. Chỉ lượt hợp lệ được báo. Gửi lại cùng ID trong 7 ngày không được báo thêm. Kiểm tra cả chế độ ẩn tiền và tắt chuông.
