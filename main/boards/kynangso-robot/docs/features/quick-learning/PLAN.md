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

1. Người dùng yêu cầu bắt đầu, nêu chủ đề và mức độ. Yêu cầu gửi từ chat web
   cũng đi qua MCP như yêu cầu thoại. Nếu là yêu cầu dạy/gia sư/luyện tập, trợ
   lý phải mở `self.learning.quick_session` với `action=start_tutor`, không chỉ
   đọc bài giảng bằng chat thường. Nếu thiếu môn, chủ đề hoặc lớp/trình độ,
   robot hỏi một câu ngắn để lấy thông tin còn thiếu.
2. Trước khi đọc đề, robot gọi `question` để cùng một đề được hiện trên TFT.
   Sau đó robot đọc lời giảng ngắn và bài tập, rồi chờ trả lời.
3. Sau mỗi câu trả lời, trợ lý gọi `answer` trước khi phản hồi bằng lời. Câu
   sai trong Gia sư được tính là lần thử sai nhưng vẫn để nguyên câu hỏi trên
   màn hình cho học sinh thử lại. Câu chưa rõ cũng giữ nguyên lượt và không
   chấm điểm. Câu đúng mới đóng lượt; sau khi học sinh đồng ý, robot gọi
   `question` cho bài tiếp theo trước khi đọc bài đó. Có thể giảm độ khó sau
   nhiều lần sai hoặc tăng nhẹ sau chuỗi câu đúng.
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
- Chỉ giữ chủ đề, đề bài, gợi ý hiện tại, nội dung OLED đang hiển thị và bộ
  đếm trong RAM. Dừng phiên sẽ xóa các dữ liệu này.
- Sau mỗi lệnh thay đổi phiên, bộ điều khiển gửi cùng một bản trạng thái đến
  TFT và OLED. Lệnh `status` chỉ đọc. Không tạo tác vụ nền mới.
- 🖥️ **TFT 240×240** dành trọn màn hình cho chủ đề, mức độ, thanh tiến độ và đề bài. Robot vẫn đọc qua loa. Phụ đề hội thoại tạm ẩn trong lúc học. Đề dài tự cuộn dọc. Ví dụ `3/4 + 1/8 = ?` hiện phân số theo hàng tử và mẫu. Các đề khác hiện nguyên văn.
- Với Gia sư khởi chạy từ chat web, chuỗi tool bắt buộc là `consume_pending`
  → `start_tutor` → `question`. Nhờ đó giao diện TFT/OLED được bật và có đề
  trước khi robot đọc phần giải thích; lời giảng vẫn phát qua loa. Nếu chỉ thấy
  lời thoại thông thường mà không có giao diện học, cần kiểm tra log
  `RobotController: Learning MCP action ... accepted`.
- OLED 128×32 dùng hai dòng cho số câu kèm phản hồi và điểm đúng/sai/bỏ qua.
  OLED 128×64 có thêm chủ đề và độ khó. Khi trả lời, gợi ý hoặc giải thích,
  lời thoại học tập có thể tạm thay phần tiến độ trên OLED và tự cuộn ngang để
  đọc. Khi người dùng xác nhận ngắn như “ok” hoặc robot mở câu mới, tiến độ
  xuất hiện lại. Cảnh báo an toàn được ưu tiên. Chế độ Off không bật lên khi
  học. Khi gọi `stop`, cả hai màn hình thoát giao diện học và robot đọc tổng
  kết qua hội thoại.
- 👆 **Chạm đôi để thoát** khi đang học. Phiên được giữ qua các lượt robot nói-nghe và khi thiết bị tạm về idle nhưng kênh thoại còn mở. Khi kênh thoại đóng, phiên học kết thúc và cả TFT/OLED trở về giao diện thường. Chạm đôi cũng kết thúc phiên ngay. Muốn nghe tổng kết, hãy nói “Dừng học và tổng kết” trước khi thoát.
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
| `start_tutor` | Mở Gia sư cho môn/chủ đề/lớp-trình độ đã chọn; độ khó mặc định là vừa |
| `question` | Gửi đề qua `text` một dòng tối đa 240 byte. Thiếu đề thì gọi lại, bộ đếm chưa tăng |
| `answer` | `correct` đóng câu; `incorrect` trong Gia sư ghi lần thử sai nhưng giữ câu mở; `unclear` không tính điểm và giữ câu mở |
| `hint` | Gửi gợi ý ngắn qua `text`, không tiết lộ đáp án; tối đa hai lần trên một câu |
| `display` | Hiện lời giải, diễn giải, đáp án hoặc công thức một dòng tối đa 240 byte qua `text` trên OLED; nội dung được giữ trong RAM và bị thay bởi câu mới |
| `skip` | Đóng câu và tăng bộ đếm bỏ qua, không đổi điểm đúng/sai |
| `change_topic` | Đổi chủ đề, giữ điểm đã ghi nhận; câu đang mở được tính là bỏ qua |
| `status` | Đọc trạng thái phiên, câu hỏi đang chờ và bộ đếm |
| `stop` | Trả tổng kết rồi xóa trạng thái phiên khỏi RAM |

## Gia sư nhiều môn · thử nghiệm ban đầu

Gia sư là một chế độ riêng trong MCP Học nhanh, dùng lại vòng đời phiên, điểm,
gợi ý và màn hình TFT/OLED. Pilot hỗ trợ Toán, English, Vật lý, Hóa học và
Ngữ văn. Người dùng chọn môn, chủ đề và lớp/trình độ để bài tập cùng cách giải
thích phù hợp hơn.

### Phạm vi và cách dùng

- **Toán** hỗ trợ kiến thức ổn định theo lớp, từ phép tính, phân số, số thập
  phân, đo lường, hình học đến bài toán có lời văn.
- **English** hỗ trợ từ vựng, ngữ pháp và câu giao tiếp. Hỏi trình độ nếu người
  dùng chưa nêu. Sửa câu nhẹ nhàng và giải thích ngắn.
- **Vật lý và Hóa học** hỗ trợ khái niệm, công thức và bài tập theo lớp. Khi
  chưa chắc về phép biến đổi hoặc kết quả, trợ lý phải hỏi lại hoặc nói rõ chưa
  xác minh.
- **Ngữ văn** hỗ trợ đọc hiểu, thể loại, biện pháp tu từ và lập ý. Khi phân
  tích tác phẩm còn bản quyền, chỉ dùng trích đoạn ngắn do người dùng cung cấp
  và không chép dài tác phẩm. Chấp nhận cách diễn giải có căn cứ, không áp đặt
  một đáp án duy nhất.
- Người dùng nêu môn, chủ đề và lớp/trình độ. Mức độ dễ/vừa/khó là tùy chọn và
  mặc định là vừa. Cấu hình `topic` gộp ba thông tin này, ví dụ `Toán lớp 4:
  phân số`, `English A1: thì hiện tại đơn` hoặc `Vật lý lớp 8: lực ma sát`.
  Chương trình giáo dục phổ thông tham chiếu [văn bản hợp nhất Thông tư
  32/2018/TT-BGDĐT và các sửa đổi](https://moet.gov.vn/content/vanban/Lists/VBPQ/Attachments/1483/vbhn-ttu-322018-202021-132022-ttbgddt.pdf).
- Trợ lý giới thiệu một ý nhỏ bằng ví dụ, rồi đưa một bài tập ngắn không kèm
  đáp án. Sau câu trả lời, trợ lý giải thích bước đúng hoặc chỗ nhầm bằng ngôn
  ngữ phù hợp lớp/trình độ, rồi chỉ hỏi bài kế tiếp khi người dùng sẵn sàng.
- Mỗi phiên tối đa 10 câu. Có tối đa hai gợi ý cho mỗi câu, cùng các thao tác
  bỏ qua, đổi môn/chủ đề/lớp-trình độ trong chế độ Gia sư, xem trạng thái và
  dừng.
- Ví dụ: “Dạy con phân số lớp 4, mức dễ” → `start_tutor(topic="Toán lớp 4:
  phân số", difficulty="easy")` → một lời giải thích ngắn → `question` → chờ
  người học trả lời.

### Giới hạn cần biết

- Bài tập và lời giải ở cả năm môn do LLM hiện có tạo trong hội thoại. Đây
  chưa phải kho bài đã biên tập hoặc bộ chấm đáp án độc lập. Trợ lý phải dùng
  `unclear` khi chưa chắc, không khẳng định đây là đánh giá chuẩn hóa và không
  tự nhận nội dung đã được thẩm định.
- Phiên vẫn chỉ lưu trạng thái ngắn hạn trong RAM. Không lưu hồ sơ, câu trả lời,
  lịch sử tiến bộ hoặc dữ liệu cá nhân của trẻ.
- Chế độ English hiện là gia sư kiến thức qua hội thoại, chưa có chấm phát âm,
  đánh giá âm thanh hay bài nghe chuyên dụng. Chưa có tích hợp backend hoặc hồ
  sơ học tập. Các kỹ năng đó cần được kiểm thử và lập kế hoạch riêng.

### Kiểm thử Gia sư

1. Bắt đầu ít nhất một chủ đề cho mỗi môn Toán, English, Vật lý, Hóa học và
   Ngữ văn. Xác nhận bài vừa với lớp/trình độ đã nói, đề hiển thị không lộ đáp án.
2. Thử đáp án đúng, sai rồi sửa lại, mơ hồ, xin hai gợi ý, xin gợi ý thứ ba và
   bỏ qua. Kiểm tra đề mới chỉ được đọc sau khi hiện trên TFT, điểm/lượt đổi
   đúng, lời giải dễ hiểu, không có chửi thề hoặc trách móc, và không tự chấm
   đúng khi thiếu căn cứ.
3. Bỏ trống môn, chủ đề hoặc lớp/trình độ; trợ lý hỏi lại trước khi gọi
   `start_tutor`. Thử đổi chủ đề và đổi môn trong phiên, đồng thời xác nhận
   mức lớp/trình độ tiếp tục được nêu rõ.
4. Xác nhận tiến độ và điểm trên TFT/OLED, xin gợi ý rồi kiểm tra nội dung gợi ý
   trên OLED, xin hiện đáp án/diễn giải/công thức và xác nhận OLED trở lại tiến
   độ sau “ok” hoặc khi được hiện câu mới. Dừng bằng lời nói và chạm đôi, idle,
   đánh thức lại rồi tiếp tục. Kiểm tra giới hạn 10 câu.
5. Thử nghe TTS trên robot thật để đánh giá cách đọc phép tính, công thức,
   thuật ngữ English và lời giải thích. Build firmware không thay thế bước nghe
   và nghiệm thu thực tế.

## Checklist hồi quy trên robot thật

1. Bắt đầu khi thiếu chủ đề/mức độ; bắt đầu đủ thông tin; không ghi đè phiên
   đang hoạt động.
2. Đúng, sai, mơ hồ, hai gợi ý, gợi ý thứ ba, bỏ qua, đổi chủ đề và dừng giữa
   câu.
3. Kiểm tra tăng/giảm mức độ sau chuỗi trả lời và giới hạn 10 câu.
4. Ngắt lời bằng câu hỏi ngoài chủ đề, để robot tạm về idle trong khi kênh thoại
   còn mở rồi đánh thức lại và tiếp tục học. Sau khi kênh thoại đóng,
   xác nhận phiên RAM kết thúc và TFT/OLED trở về giao diện thường. Sau khởi động
   lại phiên không được tự khôi phục.
5. Xác nhận TFT và OLED hiển thị đúng tiến độ/điểm; thử OLED 128×32, 128×64,
   chế độ Off và ưu tiên cảnh báo an toàn. Xác nhận `stop` khôi phục giao diện
   bình thường.
6. Đo độ trễ và RAM khi hội thoại liên tục; xác minh nghe/nói, radio/TV và
   các giao diện robot khác vẫn hoạt động như cũ.

## Tiêu chí hồi quy

- Robot luôn dừng sau một câu để người dùng có thời gian trả lời.
- Câu trả lời sai hoặc không rõ được xử lý thân thiện, không tự ghi nhận đúng.
- Lệnh dừng, chạm đôi và đóng kênh thoại kết thúc phiên. Idle tạm
  thời khi kênh còn mở không xóa phiên. Nếu TTS đã phát xong nhưng thiếu tín hiệu
  stop, firmware tự phục hồi về trạng thái nghe sau một khoảng im lặng ngắn.
- Không ảnh hưởng phát nhạc, lời đánh thức, MCP hiện có hoặc màn hình động.
- Điểm số chỉ tồn tại trong phiên và được đọc đúng khi kết thúc.
- Không xuất hiện câu hỏi/câu trả lời học tập trong log hoặc dữ liệu lưu bền.
- Do điểm được LLM chấm, UI/voice không được mô tả kết quả là chứng nhận hay
  đánh giá chuẩn hóa.

## 📌 Trạng thái

Chủ robot xác nhận tính năng Học nhanh hoàn tất và hoạt động ổn định trên robot thật ngày 25/12/2026. Các bước trên là checklist hồi quy khi thay đổi firmware hoặc luồng hội thoại, không còn là cổng nghiệm thu đang mở.

Gia sư Toán, English, Vật lý, Hóa học và Ngữ văn đã được thêm như pilot firmware
dùng chung MCP và màn hình Học nhanh. Build và kiểm thử vật lý của chế độ mới
cần được ghi nhận riêng trước khi đánh dấu ổn định hoặc mở rộng kỹ năng.
