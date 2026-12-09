# Xáo trộn danh sách

Tính năng nhận danh sách tên, món ăn hoặc nhãn bất kỳ qua chat/giọng nói, xáo trộn thứ tự
trên robot và trình bày toàn bộ kết quả thành danh sách đánh số trên TFT. Mỗi nhãn có màu
nổi bật được chọn ngẫu nhiên cho lần hiển thị đó.

## Câu nói mẫu

- “Xáo trộn thứ tự: phở, bún bò, cơm tấm và bánh cuốn.”
- “Sắp xếp ngẫu nhiên danh sách An, Bình, Chi, Dũng để chọn thứ tự thuyết trình.”
- “Shuffle these labels randomly: morning, afternoon, evening.”

Trợ lý giữ nguyên từng nhãn và gửi mỗi mục trên một dòng. Robot trả lại thứ tự đã xáo trộn
để trợ lý có thể đọc kết quả.

## Luồng MCP và TFT

1. Firmware đăng ký MCP tool `self.robot.random_list.shuffle` với tham số `items` dạng văn bản
   nhiều dòng. MCP server hiện nhận các kiểu dữ liệu đơn; cách xuống dòng giữ nguyên hợp đồng
   MCP chung, không cần thay đổi parser hoặc backend.
2. Tool bỏ dòng trống, kiểm tra giới hạn và xáo trộn bằng Fisher–Yates với số ngẫu nhiên từ
   `esp_random()`. Danh sách và kết quả chỉ được giữ trong RAM.
3. TFT hiển thị thẻ toàn màn hình với số thứ tự tăng dần và màu riêng cho mỗi nhãn. Nếu danh
   sách dài hơn vùng hiển thị, các mục cuộn từ trên xuống rồi lặp lại.
4. Thẻ hiện trong 30 giây khi TFT rảnh. Radio, nhạc, TV, đồng hồ, ảnh và các màn hình ưu tiên
   khác luôn được giữ quyền hiển thị; bộ đếm danh sách tạm dừng khi bị che và tiếp tục khi TFT
   rảnh. Sau khi thẻ kết thúc, Màn hình chính động được phép tiếp tục theo cấu hình.

## Giới hạn

| Hạng mục | Giới hạn |
| --- | ---: |
| Số nhãn mỗi lần | 2–16 |
| Độ dài mỗi nhãn | 64 byte UTF-8 |
| Tổng chuỗi `items` | 1.536 byte |
| Thời gian TFT | 30 giây hiển thị, không tính lúc màn hình ưu tiên đang chạy |

Nhãn trùng lặp được giữ nguyên vì chúng có thể là các mục riêng trong danh sách. Dòng trống
được bỏ qua. Tính năng chỉ đổi thứ tự các nhãn; nếu người dùng muốn chọn duy nhất một kết quả,
hãy dùng Vòng quay chọn ngẫu nhiên (`random_choice`). Không có hiệu ứng riêng trên OLED và không
ghi danh sách vào NVS hoặc microSD.
