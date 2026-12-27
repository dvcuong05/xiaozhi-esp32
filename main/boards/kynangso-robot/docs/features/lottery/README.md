# Kết quả xổ số trên robot

![Device Bridge](https://img.shields.io/badge/Device%20Bridge-display.lottery__draw-2563EB?style=for-the-badge)
![Màn hình](https://img.shields.io/badge/TFT-hi%E1%BB%87u%20%E1%BB%A9ng%20quay%20s%E1%BB%91%20gold-D4A72C?style=for-the-badge)
![Tài nguyên](https://img.shields.io/badge/ESP32-kh%C3%B4ng%20polling-16A34A?style=for-the-badge)

> [!IMPORTANT]
> Robot chỉ nhận nội dung kết quả đã được backend chuẩn hóa. Firmware không chứa API key,
> không truy cập nguồn xổ số và không tự chọn/dự đoán số.

## Kết quả và số may mắn trên TFT

```mermaid
sequenceDiagram
  participant MCP as Backend MCP
  participant API as Lottery API nội bộ
  participant Model as Mô hình LR1-365
  participant WSS as Device Bridge WSS
  participant App as RobotController
  participant TFT as TFT KyNangSo
  participant OLED as OLED phụ (nếu có)
  MCP->>API: lấy forecast qua service token
  API->>Model: học từ kho lịch sử đến hôm qua
  Model-->>MCP: sáu số Vietlott hoặc một số cho từng đài hôm nay
  alt XSKT
    MCP->>WSS: display.lottery_tables · tên đài và số
  else Vietlott
    MCP->>WSS: display.lottery_draw · sáu bóng
  end
  WSS->>App: kiểm tra game, mode, số và giới hạn text
  App->>TFT: các ô số gold chạy rồi dừng lần lượt
  App->>OLED: tóm tắt số trong thời gian ngắn
  TFT-->>App: animation xong; giữ thẻ ít nhất 7 giây và đến khi TTS đọc xong
```

### `display.lottery_draw`

Backend gửi payload qua Device Bridge WSS. Robot chấp nhận các trang giải XSKT qua
`display.lottery_tables` và ba loại `game` qua `display.lottery_draw`. Payload bị từ chối nếu
số lượng, miền số, số Power đặc biệt hoặc độ dài nội dung không hợp lệ. Robot không truy cập API
và không tự suy đoán kết quả.

| Trường hợp | TFT | OLED phụ |
| --- | --- | --- |
| Tra Mega/Power theo kỳ | Sáu số chính lớn, đậm; Power có thêm ô số đặc biệt | Tóm tắt ngắn nếu màn hình khả dụng |
| Xin số tham khảo XSKT | Một trang cho từng đài mở thưởng hôm nay, kèm đuôi hai chữ số LR1-365 | Tóm tắt ngắn nếu màn hình khả dụng |
| Xin số may mắn Mega/Power | Sáu bóng chính do LR1-365 xếp hạng trong miền hợp lệ | Tóm tắt ngắn nếu màn hình khả dụng |
| Có vé trúng/không trúng | Dòng trạng thái tương ứng, giữ màu tương phản | Không khẳng định thưởng tiền mặt |

Các ô số dùng nền tối, viền và chữ vàng gold; hiệu ứng chạy liên tục rồi dừng từng ô theo thứ tự. Với một số XSKT, chữ số lớn hơn và căn giữa trong ô. Tiêu đề giữ gọn là “Số may mắn”; loại hình/miền nằm ở dòng dưới, còn footer được nâng lên để không bị cắt.

Bảng kết quả XSKT có hai cột `GIẢI` và `KẾT QUẢ`. Nhãn ngắn viết hoa theo thứ hạng (`GIẢI I`, `GIẢI 2` đến `GIẢI 8`; giải đặc biệt là `ĐẶC BIỆT`), mỗi giải chiếm một hàng và các dãy số dài tự xuống dòng trong ô kết quả.
Animation chạy bằng LVGL timer ngắn hạn, không tạo task, không ghi NVS/microSD, không tải ảnh,
không polling. Với Mega/Power Vietlott, TFT giữ kết quả tối thiểu 7 giây tính theo thời gian
màn hình thực sự được hiển thị. Nếu robot còn đọc kết quả, thẻ tiếp tục nằm trên TFT đến khi
giọng đọc kết thúc. Audio phát song song, không thay thẻ kết quả bằng audio visualizer. Khi bị
một trạng thái hiển thị ưu tiên cao che khuất, thời gian giữ được tạm dừng và tiếp tục khi thẻ
hiện lại. Hết thời gian và hết lời đọc, TFT trở về giao diện trước đó. Animation quay số vẫn
chạy theo nhịp riêng và kết thúc trước thời điểm đóng thẻ khi cần.

Với XSKT theo đài, cách cuộn bảng và thời điểm trở về giao diện trước không đổi.

Lệnh `display.lottery_result` cũ vẫn phục vụ thông báo kết quả XSKT và trạng thái dò vé ngắn;
`display.lottery_draw` dành cho các bộ số Vietlott và số may mắn.

## Nghiệm thu

- [x] Giữ `display.lottery_result` cho thẻ thông báo ngắn; thêm `display.lottery_draw` và xác thực payload.
- [x] Thêm giao diện TFT gold, animation dừng số theo thứ tự và thông báo OLED tùy chọn.
- [x] Build board KyNangSo 2.5.5 bằng `kynangso-build-firmware.bat`; app `0x393bc0` byte, còn `0x5c440` byte (9%) trong partition ứng dụng.
- [x] Chủ robot nghiệm thu đầy đủ tính năng xổ số và xác nhận hoạt động ổn định trên robot thật.

**Trạng thái:** đã tích hợp, build và được chủ robot nghiệm thu trên thiết bị thật.

Khi người dùng hỏi, Backend MCP luôn gọi Lottery API nội bộ qua service token.
XSKT lấy một dự báo riêng cho từng đài mở thưởng trong miền hôm nay, đọc cặp
tên đài - số và gửi một trang TFT cho mỗi đài bằng `display.lottery_tables`.
Vietlott gửi sáu bóng qua `display.lottery_draw`. Firmware không có API key,
không tự tính số, không polling và không lưu lựa chọn. Mô hình lịch sử không
bảo đảm trúng hoặc làm tăng cơ hội. Chi tiết xem
[tài liệu dịch vụ xổ số](../../../../../../../xiaozhi-kynangso-services/docs/features/lottery/README.md).

### Lịch xổ số theo thứ trong tuần

Lịch chỉ cần giờ và một hoặc nhiều thứ lặp lại; không gắn với ngày người dùng
tạo lịch. Khi mỗi lượt đến hạn, firmware xác định ngày hiện tại của lượt đó và
giữ ngày này cho tối đa ba lần retry. Miền Trung/Nam có thể trả nhiều đài; robot
chấp nhận tối đa 24 trang theo giới hạn bảng hiện có.

Backend không đợi toàn miền hoàn tất: nếu có ít nhất một đài đã có bảng giải đầy
đủ, lịch trả các đài sẵn sàng để robot hiển thị. Chỉ khi chưa có đài hoàn chỉnh
mới trả `pending` và kích hoạt retry. Vietlott tiếp tục chờ kỳ quay hoàn chỉnh.

Mỗi dòng giải XSKT chấp nhận tối đa 7 số. Giới hạn cũ là 6 đã khiến firmware từ
chối toàn bộ kết quả miền Nam: Giải 4 có 7 số mỗi đài. Khi gặp log
“Dữ liệu kết quả xổ số không hợp lệ”, cần kiểm tra firmware đã được build và
flash với parser mới hay chưa.

### Bảng kết quả trên TFT

Mỗi đài có một trang tự cuộn trong khoảng 15 giây. Nhãn hạng giải được chuẩn hóa thành tiếng Việt viết hoa (`ĐẶC BIỆT`, `GIẢI I`, `GIẢI 2` đến `GIẢI 8`) kể cả khi backend gửi mã nội bộ như `db`, `g1`. Ngày quay hiển thị theo định dạng Việt Nam `dd-mm-yyyy`; dữ liệu ISO chỉ dùng cho kiểm tra lịch. Miền Bắc hiển thị từ Đặc biệt đến Giải Bảy, miền Trung và miền Nam từ Giải Tám đến Đặc biệt. Robot đọc giải đặc biệt từng đài. Khi dò vé, giải đặc biệt XSKT và vé Vietlott trúng có pháo hoa; giải thường XSKT có hiệu ứng nhẹ hơn.
