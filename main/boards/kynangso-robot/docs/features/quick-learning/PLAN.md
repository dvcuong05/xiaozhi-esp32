# Học nhanh cùng robot

## Mục tiêu

Tạo một phiên hỏi đáp ngắn bằng giọng nói để người dùng luyện kiến thức theo
chủ đề và mức độ đã chọn. Robot đặt từng câu, chờ trả lời, phản hồi rõ đúng sai,
giải thích ngắn rồi chọn độ khó phù hợp cho câu kế tiếp.

## Phạm vi bản đầu

- Chủ đề do người dùng nói, ví dụ phép nhân, từ vựng tiếng Anh hoặc lịch sử Việt Nam.
- Chọn mức độ đơn giản bằng hội thoại, không cần tạo tài khoản hay cấu hình trên web.
- Mỗi lượt chỉ hỏi một câu và dừng nói để chờ câu trả lời.
- Phản hồi ngắn, đọc được bằng TTS và hiển thị đề bài riêng trên TFT.
- Hỗ trợ “gợi ý”, “bỏ qua”, “giải thích thêm”, “đổi chủ đề” và “dừng”.
- Giữ điểm và mức độ trong phiên hiện tại. Chưa lưu hồ sơ học tập dài hạn.

## Luồng tương tác

1. Người dùng yêu cầu bắt đầu, nêu chủ đề và mức độ. Nếu thiếu một trong hai,
   robot hỏi một câu ngắn để lấy thông tin còn thiếu.
2. Robot đặt một câu hỏi, chờ người dùng trả lời và giữ lượt nghe ở trạng thái
   hội thoại thông thường.
3. Robot xác nhận câu trả lời, nêu lý do ngắn và hỏi câu kế tiếp. Có thể giảm
   độ khó sau nhiều câu sai hoặc tăng nhẹ sau chuỗi câu đúng.
4. Người dùng có thể dừng bất cứ lúc nào. Robot đọc số câu đã làm và số câu
   đúng trong phiên.

```mermaid
sequenceDiagram
    actor U as Người dùng
    participant A as Trợ lý thoại / LLM
    participant M as MCP trên robot
    participant S as QuickLearningSession (RAM)
    U->>A: Chủ đề + mức độ
    A->>M: start(topic, difficulty)
    M->>S: Khởi tạo phiên
    A->>M: question(text)
    M->>S: Đánh dấu một câu đang chờ
    S-->>A: Số câu + mức độ hiện tại
    A-->>U: Đọc một câu hỏi, rồi chờ
    U->>A: Trả lời / xin gợi ý / bỏ qua
    A->>M: answer, hint hoặc skip
    M->>S: Cập nhật trạng thái và điểm trong RAM
    S-->>A: Kết quả hoặc hướng dẫn xử lý
    A-->>U: Đọc phản hồi qua loa, cập nhật thẻ học và điểm
    U->>A: Dừng hoặc tiếp tục
```

## Thiết kế MVP đã chọn

- MCP `self.learning.quick_session` giữ phiên, lượt hỏi, mức độ và điểm trong
  đối tượng `QuickLearningSession` của `RobotController`. Các thao tác được
  khóa bằng mutex vì MCP callback có thể chạy ngoài application task.
- Mỗi câu cần một lời gọi `question` để mở trạng thái chờ và lời gọi `answer`,
  `skip` hoặc đổi chủ đề để đóng câu. Gợi ý giữ nguyên câu hỏi đang chờ; tối đa
  hai gợi ý cho một câu. Câu trả lời mơ hồ không được tính đúng/sai và không
  đóng câu hỏi.
- Chọn một trong ba mức `easy`, `medium`, `hard`. Ba câu đúng liên tiếp tăng
  một mức; hai câu sai liên tiếp giảm một mức. Mỗi phiên tối đa 10 câu.
- Chỉ giữ chủ đề, đề bài, gợi ý hiện tại và bộ đếm trong RAM. Dừng phiên sẽ xóa các dữ liệu này.
- Sau mỗi lệnh thay đổi phiên, bộ điều khiển gửi cùng một bản trạng thái
  đến TFT và OLED. Lệnh `status` chỉ đọc. Không tạo tác vụ nền mới.
- 🖥️ **TFT 240×240** dành trọn màn hình cho chủ đề, mức độ, thanh tiến độ và đề bài. Robot vẫn đọc qua loa. Phụ đề hội thoại tạm ẩn trong lúc học. Đề dài tự cuộn dọc. Ví dụ `3/4 + 1/8 = ?` hiện phân số theo hàng tử và mẫu. Các đề khác hiện nguyên văn.
- OLED 128×32 dùng hai dòng cho số câu kèm phản hồi và điểm đúng/sai/bỏ qua.
  OLED 128×64 có thêm chủ đề và độ khó. Cảnh báo an toàn được ưu tiên.
  Chế độ Off không bật lên khi học. Khi gọi `stop`, cả hai màn hình
  thoát giao diện học và robot đọc tổng kết qua hội thoại.
- 👆 **Chạm đôi để thoát** khi đang học. Khi kênh thoại đóng hoặc robot về trạng thái nghỉ, phiên học cùng câu hỏi và điểm vẫn được giữ trong RAM. Giao diện học tiếp tục nằm trên TFT/OLED để người dùng đánh thức robot và nối tiếp. Phiên chỉ kết thúc khi người dùng yêu cầu dừng hoặc chạm đôi để thoát. Muốn nghe tổng kết, hãy nói “Dừng học và tổng kết” trước khi thoát.
- Nếu người dùng chen một yêu cầu khác, không chấm nó như đáp án. Giữ phiên
  trong RAM và chỉ hỏi tiếp khi người dùng muốn học tiếp; dùng `status` để
  khôi phục câu đang chờ.
- Để giữ khoảng trống trong tool inventory (tối đa 32 tool thoại theo cấu hình
  hiện tại), ba thao tác OLED được gom thành `self.robot.oled`; ba tên gọi cũ
  tiếp tục tồn tại dưới dạng user-only MCP aliases. Sau refactor, firmware có
  tối đa 31 tool hiển thị từ board cộng các tool common.
- Không tải tập dữ liệu hoặc mô hình xuống robot. Nội dung được tạo trong
  phiên hội thoại bằng năng lực LLM hiện có.
- Không trình bày nội dung cần cập nhật theo thời gian thực như kiến thức chắc
  chắn. Khi người dùng hỏi dữ kiện mới, chuyển về luồng tra cứu phù hợp.
- Điểm do LLM đánh giá từ hội thoại, không có bộ đáp án để xác minh độc lập.
  Khi không chắc, trợ lý phải ghi `unclear`; không khẳng định độ chính xác như
  bài kiểm tra có chấm điểm chuẩn hóa.

## Hợp đồng thao tác MCP

| `action` | Hành vi |
| --- | --- |
| `start` | Bắt đầu nếu có chủ đề và mức độ; nếu thiếu thì hỏi người dùng, không tạo phiên |
| `question` | Gửi đề qua `text` một dòng tối đa 240 byte. Thiếu đề thì gọi lại, bộ đếm chưa tăng |
| `answer` | Nhận `correct`, `incorrect` hoặc `unclear`; chỉ hai kết quả đầu đóng câu |
| `hint` | Gửi gợi ý ngắn qua `text`, không tiết lộ đáp án; tối đa hai lần trên một câu |
| `skip` | Đóng câu và tăng bộ đếm bỏ qua, không đổi điểm đúng/sai |
| `change_topic` | Đổi chủ đề, giữ điểm đã ghi nhận; câu đang mở được tính là bỏ qua |
| `status` | Đọc trạng thái phiên, câu hỏi đang chờ và bộ đếm |
| `stop` | Trả tổng kết rồi xóa trạng thái phiên khỏi RAM |

## Kiểm chứng còn lại trên robot thật

1. Bắt đầu khi thiếu chủ đề/mức độ; bắt đầu đủ thông tin; không ghi đè phiên
   đang hoạt động.
2. Đúng, sai, mơ hồ, hai gợi ý, gợi ý thứ ba, bỏ qua, đổi chủ đề và dừng giữa
   câu.
3. Kiểm tra tăng/giảm mức độ sau chuỗi trả lời và giới hạn 10 câu.
4. Ngắt lời bằng câu hỏi ngoài chủ đề, để robot về idle rồi đánh thức lại và
   tiếp tục học; kiểm tra câu đang chờ và điểm vẫn còn. Sau mất WSS, phiên
   RAM giữ nguyên đến khi kết nối lại; sau khởi động lại phiên không được tự
   khôi phục.
5. Xác nhận TFT và OLED hiển thị đúng tiến độ/điểm; thử OLED 128×32, 128×64,
   chế độ Off và ưu tiên cảnh báo an toàn. Xác nhận `stop` khôi phục giao diện
   bình thường.
6. Đo độ trễ và RAM khi hội thoại liên tục; xác minh nghe/nói, radio/TV và
   các giao diện robot khác vẫn hoạt động như cũ.

## Điều kiện nghiệm thu

- Robot luôn dừng sau một câu để người dùng có thời gian trả lời.
- Câu trả lời sai hoặc không rõ được xử lý thân thiện, không tự ghi nhận đúng.
- Lệnh dừng và chạm đôi kết thúc phiên; lượt thoại thông thường hoặc idle không
  xóa phiên và không che giao diện học bằng màn hình động.
- Không ảnh hưởng phát nhạc, lời đánh thức, MCP hiện có hoặc màn hình động.
- Điểm số chỉ tồn tại trong phiên và được đọc đúng khi kết thúc.
- Không xuất hiện câu hỏi/câu trả lời học tập trong log hoặc dữ liệu lưu bền.
- Do điểm được LLM chấm, UI/voice không được mô tả kết quả là chứng nhận hay
  đánh giá chuẩn hóa.

## 📌 Trạng thái

Bản sửa 15/12/2026 bổ sung thẻ học toàn màn hình và tự thoát. Cần xác nhận trên robot thật bằng câu “Đố mình cộng phân số mức dễ”. Thử xin gợi ý, chạm đôi và bắt đầu lại từ câu 1. Ở lần thứ hai, im lặng đến khi robot kết thúc hội thoại và kiểm tra cả hai màn hình.
