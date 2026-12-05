# Kết quả xổ số trên robot

![Device Bridge](https://img.shields.io/badge/Device%20Bridge-display.lottery__result-2563EB?style=for-the-badge)
![Màn hình](https://img.shields.io/badge/TFT-biểu%20cảm%20·%20thông%20báo-0F766E?style=for-the-badge)
![Tài nguyên](https://img.shields.io/badge/ESP32-không%20polling-16A34A?style=for-the-badge)

> [!IMPORTANT]
> Robot chỉ nhận nội dung kết quả đã được backend chuẩn hóa. Firmware không chứa API key,
> không truy cập nguồn xổ số và không tự chọn/dự đoán số.

## Luồng hiển thị

```mermaid
sequenceDiagram
  participant MCP as Backend MCP
  participant WSS as Device Bridge WSS
  participant App as RobotController
  participant TFT as TFT/OLED
  MCP->>WSS: display.lottery_result
  WSS->>App: kiểm tra outcome/title/detail
  App->>TFT: biểu cảm 5 giây + thông báo 15 giây
  App->>TFT: OLED phụ 15 giây nếu khả dụng
```

Backend gửi một payload ngắn qua WSS. `outcome` chỉ nhận `win`, `no_win`, `results`;
`title` tối đa 72 byte và `detail` tối đa 128 byte. Robot xác thực độ dài và ký tự điều khiển,
sau đó xếp một callback UI qua `Application::Schedule`.

| `outcome` | Biểu cảm TFT | Nội dung |
| --- | --- | --- |
| `win` | Vui trong 5 giây | Lời chúc mừng kèm cấp giải tham khảo |
| `no_win` | Buồn nhẹ trong 5 giây | Câu chia buồn vui vẻ |
| `results` | Trung tính | Kết quả kỳ quay, không có vé để dò |

Thông báo TFT tồn tại 15 giây; OLED phụ hiện cùng nội dung nếu được lắp và sẵn sàng.
Sau đó màn hình tự trở về trạng thái hiện hành. Lệnh không ghi NVS/microSD, không tạo task,
không tải ảnh và không chạy polling; firmware không quyết định tiền thưởng hoặc tính pháp lý vé.

## Nghiệm thu

- [x] Thêm `display.lottery_result` vào router MCP Device Bridge và xác thực payload.
- [x] Thêm biểu cảm và thông báo có thời hạn vào `RobotController`.
- [x] Build board KyNangSo 2.5.5; app 0x386cb0 byte, còn 0x69350 byte trong partition ứng dụng.
- [ ] Thử trên robot thật: kết quả, vé trúng/không trúng, OLED có/không có, và một màn ưu tiên cao đang mở.

**Trạng thái:** phần mã đã tích hợp và build thành công trên nhánh hiện tại; robot thật chưa được flash/xác nhận.

Backend chỉ gọi XoSoAPI khi người dùng hỏi; không polling, webhook hay lưu kết quả. Chi tiết xem [tài liệu dịch vụ xổ số](../../../../../../../xiaozhi-kynangso-services/docs/features/lottery/README.md).
