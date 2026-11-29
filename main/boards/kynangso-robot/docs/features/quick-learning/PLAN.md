# Học nhanh cùng robot

## Mục tiêu

Tạo một phiên hỏi đáp ngắn bằng giọng nói để người dùng luyện kiến thức theo
chủ đề và mức độ đã chọn. Robot đặt từng câu, chờ trả lời, phản hồi rõ đúng sai,
giải thích ngắn rồi chọn độ khó phù hợp cho câu kế tiếp.

## Phạm vi bản đầu

- Chủ đề do người dùng nói, ví dụ phép nhân, từ vựng tiếng Anh hoặc lịch sử Việt Nam.
- Chọn mức độ đơn giản bằng hội thoại, không cần tạo tài khoản hay cấu hình trên web.
- Mỗi lượt chỉ hỏi một câu và dừng nói để chờ câu trả lời.
- Phản hồi ngắn, đọc được bằng TTS và có thể hiển thị trạng thái/câu hỏi hiện tại trên TFT.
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

## Ràng buộc kỹ thuật

- Ưu tiên điều phối hội thoại hiện có và không đăng ký MCP tool mới trước khi
  đo lại giới hạn tool của backend đang chạy.
- Không tải tập dữ liệu hoặc mô hình xuống robot. Nội dung được tạo trong
  phiên hội thoại bằng năng lực LLM hiện có.
- Không trình bày nội dung cần cập nhật theo thời gian thực như kiến thức chắc
  chắn. Khi người dùng hỏi dữ kiện mới, chuyển về luồng tra cứu phù hợp.
- TFT chỉ hiển thị nội dung ngắn. Bản đầu không giữ bộ đệm dài, không chạy
  tác vụ nền và không thay đổi ưu tiên audio.

## Các bước triển khai

1. Xác minh giao thức hội thoại hiện tại hỗ trợ trạng thái hỏi, chờ trả lời và
   ngắt lời mà không thêm tool mới.
2. Định nghĩa hướng dẫn hội thoại ngắn có trường chủ đề, mức độ, số câu đúng,
   số câu đã làm và lệnh thoát.
3. Bổ sung trạng thái TFT tối giản cho câu hỏi/lượt chờ, theo đúng giới hạn
   hiển thị và ưu tiên giao diện hiện tại.
4. Kiểm tra các ca trả lời đúng, sai, mơ hồ, im lặng, gợi ý, bỏ qua, đổi chủ đề,
   dừng và ngắt lời.
5. Đo thời gian phản hồi, số lượt hội thoại và RAM trong một phiên liên tục.

## Điều kiện nghiệm thu

- Robot luôn dừng sau một câu để người dùng có thời gian trả lời.
- Câu trả lời sai hoặc không rõ được xử lý thân thiện, không tự ghi nhận đúng.
- Lệnh dừng và ngắt lời kết thúc phiên mà không làm kẹt trạng thái nghe/nói.
- Không ảnh hưởng phát nhạc, lời đánh thức, MCP hiện có hoặc màn hình động.
- Điểm số chỉ tồn tại trong phiên và được đọc đúng khi kết thúc.

## Trạng thái

Đề xuất kế tiếp trong roadmap. Chưa triển khai và chưa xác minh khả năng điều
phối của backend hiện tại.
