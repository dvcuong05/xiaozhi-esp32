# 📰 Hiển thị tin tức trên robot KyNangSo

![WSS](https://img.shields.io/badge/WSS-Device_Bridge-2563EB?style=for-the-badge&logo=websocket&logoColor=white)
![TFT](https://img.shields.io/badge/DISPLAY-TFT-06B6D4?style=for-the-badge&logo=esphome&logoColor=white)
![OLED](https://img.shields.io/badge/OPTIONAL-OLED-8B5CF6?style=for-the-badge&logo=adafruit&logoColor=white)

> [!TIP]
> Robot chỉ nhận một tiêu đề ngắn từ server khi người dùng hỏi tin. Robot không tự kết nối báo, tải RSS hay chạy vòng polling.

> [!NOTE]
> Tin báo chí, bảng giá và dữ liệu bóng đá có payload riêng: `display.news`, `display.market_bulletin` và `display.football_bulletin`. Firmware không gọi provider, không tự làm mới dữ liệu và không thêm task mạng nền.

## 🔄 Luồng hiển thị

```mermaid
sequenceDiagram
    participant MCP as KyNangSo MCP
    participant WSS as WSS Device Bridge
    participant FW as Firmware
    participant TFT as TFT
    participant OLED as OLED phụ
    MCP->>WSS: display.news (headline, source)
    WSS->>FW: Lệnh đã xác thực theo robot
    FW->>FW: Kiểm tra kiểu, độ dài, ký tự điều khiển
    FW-->>WSS: queued + trạng thái OLED
    FW->>TFT: Notification tối đa 12 giây
    opt OLED đang bật và sẵn sàng
        FW->>OLED: Marquee tối đa 12 giây
    end
```

Server giữ RSS, cache, lọc nguồn và tạo kết quả MCP. Firmware chỉ xử lý hai chuỗi `headline` và `source`, rồi dùng các API hiển thị sẵn có.

## 📈 Hiển thị kết quả thị trường

Giá, tỷ giá, lãi suất hoặc cổ phiếu chỉ xuất hiện khi người dùng hỏi và backend gửi một tóm tắt cùng nguồn. Firmware xử lý payload giống tin tức; không cần biết API provider, credential, đơn vị cache hoặc cách quy đổi giá. Nội dung đã được server rút gọn trước khi gửi, còn firmware tiếp tục chặn chuỗi vượt giới hạn byte như hợp đồng ở trên.

```json
{
  "type": "display.news",
  "headline": "<tóm tắt ngắn từ dữ liệu có nguồn>",
  "source": "<nhóm dữ liệu> · <nhà cung cấp>"
}
```

TFT hiển thị notification ngắn; OLED phụ chạy marquee nếu phần cứng/driver đã bật. Việc gửi màn hình là tùy chọn: robot offline hoặc đang bận không làm hỏng kết quả MCP trả về cho người dùng.

## ⚽ Kết quả và lịch bóng đá trên TFT

MCP dùng `news_headlines` với `football_action=results`, `fixtures` hoặc `standings`; robot vẫn có đúng số tool MCP cũ. Server lấy dữ liệu theo yêu cầu, chuẩn hóa tên đội/mã đội và gửi tối đa **20 dòng ngắn** qua Device Bridge bằng lệnh `display.football_bulletin`.

| Thành phần | Hành vi |
| --- | --- |
| TFT | Nền tím `#37003C`, hàng sáng `#541E5D`, icon vector và tối đa 20 dòng. |
| BXH | Tên đội trên một dòng; nếu dài thì rút gọn bằng `…`. Cột **P** (đã đấu) và **PTS** (điểm) canh thẳng bên phải. |
| Kết quả | Một dòng cân giữa: đội nhà · tỷ số · đội khách; tên dài rút gọn bằng `…`, không xuống dòng. Bỏ giờ; tên đội và tỷ số dùng chung màu. Header phụ ghi rõ số vòng đấu và ngày. |
| Lịch thi đấu | Khi không nêu ngày, backend lấy tối đa 7 ngày tới. Header hiện ngày có trận theo `dd/mm` kèm số vòng đấu; mỗi ngày có màu cố định riêng. Mỗi hàng chỉ hiện giờ ở giữa với màu trùng ngày, tên hai đội không xuống dòng. Hỏi ngày cụ thể thì chỉ hiện ngày đó. |
| Danh sách dài | Tự cuộn liên tục trong thời gian hiển thị, không dừng ở đáy. |
| Thời lượng | 30 giây foreground; nếu màn ưu tiên cao chiếm TFT thì đồng hồ tạm dừng. Hết giờ robot trở về nội dung trước đó. |
| OLED phụ | Không có payload riêng; firmware không thêm cập nhật marquee. |
| Logo | Backend giữ cache PNG theo ID/tên đội; firmware chỉ nhận tên và số liệu dạng text, không tải ảnh hoặc dùng RAM cho JPEG/PNG. |
| Bộ nhớ robot | Không ghi NVS, microSD hay flash; không có polling, task mạng, thư viện ảnh hoặc kết nối provider mới. |

> [!TIP]
> **Nghiệm thu 12/12/2026:** chủ robot đã kiểm thử đầy đủ tính năng bóng đá và xác nhận hoạt động tốt. Không còn bước xác nhận bóng đá đang mở.

Hợp đồng WSS giới hạn title 48 byte, subtitle 32 byte, tối đa 20 dòng, tên đội hai cột chính tối đa 72 byte và trường giữa 32 byte. Payload có `layout=standings|results|fixtures`; `left/center/right` tạo ba cột. Payload có thể giữ `left_winner/right_winner` để tương thích, nhưng TFT hiện dùng chung màu cho hai đội và tỷ số. Lịch có thể gửi thêm tối đa 7 chuỗi ngày qua `dates` và mỗi hàng có `date_index` để ghép màu giờ với nhãn ngày. `label/value` vẫn được gửi dưới dạng hai cột ngắn tương thích firmware cũ; firmware mới ưu tiên tên đầy đủ trong `left`. Firmware kiểm tra kiểu và giới hạn byte trước khi xếp lệnh vào main dispatcher. Logo và dữ liệu đầy đủ được giữ ở backend cho API thể thao; xem [backend bóng đá](../../../../../../../xiaozhi-kynangso-services/docs/features/football/README.md).

Ví dụ một hàng kết quả:

```json
{
  "layout": "results",
  "label": "Arsenal",
  "value": "2-0 · Fulham",
  "left": "Arsenal",
  "center": "2-0",
  "right": "Fulham",
  "left_winner": true,
  "right_winner": false
}
```

## 📡 Hợp đồng WSS

```json
{
  "type": "display.news",
  "headline": "Tiêu đề tin ngắn",
  "source": "Tên nguồn báo"
}
```

| Trường | Giới hạn | Kiểm tra |
| --- | ---: | --- |
| `headline` | 1–160 byte UTF-8 | Không nhận ký tự điều khiển |
| `source` | 1–48 byte UTF-8 | Không nhận ký tự điều khiển |

Lệnh chỉ được chấp nhận qua Device Bridge đã xác thực. Server giới hạn mỗi robot tối đa một lần hiển thị trong 12 giây; robot không cần tự duy trì bộ đếm hoặc state mới.

## 🖥️ Hành vi màn hình

| Màn hình | Hành vi |
| --- | --- |
| **TFT** | Dùng notification sẵn có, hiển thị tiêu đề và nguồn tối đa 12 giây. |
| **OLED phụ** | Nếu OLED đã bật và driver sẵn sàng, hiển thị cùng nội dung dạng marquee tối đa 12 giây. |
| **Không có OLED** | Robot vẫn nhận lệnh và chỉ cập nhật TFT. |
| **Hết thời gian** | Cơ chế notification hiện tại đưa màn hình về nội dung trước đó. |

> [!IMPORTANT]
> Việc gửi lệnh chỉ xác nhận firmware đã xếp cập nhật UI. Cần kiểm tra trên robot thật để xác nhận cách notification tương tác với màn hình đang hoạt động.

## ⚡ Giới hạn tài nguyên

- ✅ Không thêm task, polling hay kết nối mạng mới trên robot; TFT dùng view và timer cuộn bản tin thị trường sẵn có.
- ✅ Không ghi NVS, microSD, flash hoặc lưu nội dung tin.
- ✅ Dùng `Application::Schedule()` để cập nhật UI ngoài luồng nhận lệnh WSS.
- ✅ Chỉ truyền tiêu đề và tên nguồn; không truyền toàn bài, ảnh hoặc nội dung dài.
- ✅ OLED là phần cứng tùy chọn; kiểm tra trạng thái sẵn sàng trước khi dùng.

## 🔐 An toàn và xác minh

1. WSS kiểm tra credential và định tuyến lệnh theo đúng robot.
2. Firmware kiểm tra kiểu dữ liệu, giới hạn byte và ký tự điều khiển trước khi hiển thị.
3. Nguồn RSS và URL bài gốc được kiểm soát ở server; robot không nhận URL để tự tải.

Build firmware chỉ xác nhận biên dịch thành công, chưa xác nhận hành vi màn hình trên thiết bị. Khi kiểm tra phần cứng, xác minh TFT, OLED tùy chọn và các trạng thái đang phát nhạc/TV.

📚 **Tài liệu server:** `docs/features/news/README.md` trong repo `xiaozhi-kynangso-services` mô tả MCP, RSS, quyền nguồn, cache và giới hạn server.
