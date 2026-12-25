# Kể chuyện tiếu lâm trên robot

## Mục đích

Gateway chọn truyện đã duyệt theo chủ đề, độ tuổi và thời lượng. Firmware N16R8
nhận metadata để TFT/OLED báo đang kể, không nhận toàn văn truyện và không tạo
âm thanh riêng. LLM và TTS hiện có vẫn đọc nội dung MCP trả về.

## Luồng hiển thị

```mermaid
sequenceDiagram
    participant MCP as storytelling MCP
    participant WSS as Device Bridge
    participant FW as Firmware N16R8
    participant TFT as TFT
    participant OLED as OLED phụ
    MCP->>WSS: display.story start (title, category, duration)
    WSS->>FW: Lệnh đã xác thực theo robot
    FW->>FW: Kiểm tra kiểu, độ dài và giới hạn thời gian
    FW->>TFT: Mở thẻ kể chuyện toàn màn hình
    opt OLED phụ sẵn sàng
        FW->>OLED: Tiêu đề, thể loại, trạng thái kể/nghe
    end
    FW->>TFT: Cập nhật trạng thái theo hội thoại
    FW->>FW: Mở lại listening sau khi một lượt TTS kết thúc
    FW->>TFT: Giữ thẻ và gia hạn 90 giây chờ kể tiếp
    FW->>TFT: Xóa thẻ khi lỗi, dừng hoặc hết thời gian chờ
    FW->>FW: Dừng listening khi thời gian chờ kết thúc
    FW->>OLED: Xóa thông tin tạm và khôi phục màn hình thường
```

TFT hiện tiêu đề, thể loại, trạng thái **Đang kể/Đang nghe** và hướng dẫn chạm.
Thẻ ưu tiên hơn mặt robot khi kể chuyện, nhưng không che Live TV, radio, nhạc,
cảnh báo an toàn hoặc bản tin ưu tiên cao. Lệnh hợp lệ chỉ xếp cập nhật UI lên
main task qua `Application::Schedule()`.

OLED phụ dùng khung `ShowInfo()` hiện có. Nếu không có OLED hoặc OLED lỗi, TFT
vẫn hoạt động. Thông tin OLED được dọn khi thẻ kết thúc, bị ngắt hoặc hết thời
gian dự phòng.

## Dừng và kể tiếp

- Chạm đôi khi thẻ chuyện đang hiện sẽ ngắt lời kể theo cơ chế hội thoại hiện
  có và đóng thẻ. Nếu robot đang nói, firmware chuyển sang listening để người
  dùng có thể trả lời tiếp. Nếu đang listening, chạm đôi dừng listening.
- Yêu cầu bằng lời **“dừng truyện”** gọi MCP `storytelling(action="stop")` để
  đóng thẻ và xóa thông tin OLED.
- **“Kể tiếp”** chọn một mẩu mới cùng chủ đề gần nhất. Sau mỗi lượt đọc,
  firmware tự mở lại listening để nhận câu nói tiếp theo mà không yêu cầu đánh
  thức lại. XiaoZhi chưa cung cấp offset câu/đoạn TTS có thể khôi phục, nên
  firmware không giả vờ tiếp tục đúng tại câu đang đọc dở.
- Khi TTS xong và robot về chờ, thẻ hiện **Sẵn sàng kể tiếp**. Phiên nghe được
  giữ tối đa 90 giây sau mỗi lượt trả lời. Nếu không có lượt kể mới trong
  khoảng đó, firmware dừng listening và khôi phục giao diện robot hiện hành.
  Kết nối lại để nhận lượt kế tiếp vẫn giữ nguyên thẻ.

## Hợp đồng Device Bridge

Bắt đầu hiển thị:

```json
{
  "type": "display.story",
  "action": "start",
  "title": "Bác làm vườn",
  "category": "Dân gian mới",
  "duration_seconds": 30
}
```

Dừng hiển thị:

```json
{"type": "display.story", "action": "stop"}
```

`title` tối đa 120 byte, `category` tối đa 48 byte và thời lượng từ 30 đến 210
giây. Firmware từ chối chuỗi rỗng, ký tự điều khiển, số lẻ và thời lượng ngoài
giới hạn. Payload chỉ gồm metadata hiển thị, không chứa nội dung truyện.

## Kiểm tra hồi quy

Chủ robot xác nhận tính năng hoạt động ổn định trên robot thật ngày 25/12/2026.
Checklist dưới đây dùng khi sửa luồng hoặc đổi build, không còn là cổng nghiệm
thu đang mở. Kiểm tra TFT/OLED, truyện ngắn và dài, chạm đôi khi đang nói hoặc
đang nghe, lệnh MCP dừng, quay về mặt robot và khôi phục giao diện thường sau
khi hết thời gian. Build không thay thế nghiệm thu phần cứng.
