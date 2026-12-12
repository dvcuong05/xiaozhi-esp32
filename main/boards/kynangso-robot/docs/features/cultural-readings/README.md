# 🧭 Bộ đọc hiểu văn hóa trên robot

Thần số học và phong thủy Bát Trạch dùng chung một MCP định tuyến và một thẻ TFT.
Robot không cần phân biệt hai màn hình hay chạy worker riêng.

## 🔄 Luồng từ câu thoại đến TFT

```text
Câu người dùng
   ↓ chọn reading_type
Backend MCP cultural_reading
   ├─ numerology → event numerology.reading ─┐
   └─ feng_shui  → event feng_shui.reading  ─┴→ Device Bridge
                                                   ↓
                                         CulturalReading → TFT
```

| Nhánh | Payload cần thiết | Hiển thị chính |
| --- | --- | --- |
| `numerology` | Số chủ đạo, ngày cá nhân và nội dung ngắn | Thẻ thần số học vui |
| `feng_shui` | Kua theo năm Lập Xuân, nhóm mệnh, bốn hướng và ghi chú bối cảnh | Thẻ phong thủy Bát Trạch |

Firmware giữ event numerology cũ để tương thích. Cả hai đều dùng chung một view,
timer 30 giây và luồng phục hồi giao diện. Thẻ không tạo task hoặc buffer lớn mới.
V1.1 tính mốc năm ở backend; payload TFT vẫn gọn và không chứa ngày/giờ sinh.

## 🗣️ Hành vi hội thoại

- Câu hỏi rõ “thần số học” chọn nhánh `numerology`.
- Câu hỏi về hướng hợp mệnh/phong thủy Bát Trạch chọn `feng_shui`.
- “Xem bói vui” chung chung thì hỏi người dùng muốn loại nào, không đoán.
- Bói bài/tử vi tổng quát chưa hỗ trợ. Có thể thêm làm nhánh mới sau khi chốt
  cách xem và giới hạn nội dung; không cần MCP riêng cho từng nhánh.

## ✅ Trạng thái kiểm chứng

Chủ robot xác nhận thần số học cũ vẫn ổn và đã thử câu “xem phong thủy”; robot
hiện được kết quả trên TFT. Backend Bát Trạch V1.1 đã deploy; firmware ESP32-S3
không cần đổi cho phiên bản này. Còn chờ xác nhận trên robot về ngày sinh hai
bên Lập Xuân, lời luận theo bối cảnh (bàn/giường/nhà), continuous scroll, đọc
giọng nói trong nền và trở về giao diện trước đó. Checklist nằm trong
[hướng dẫn Bát Trạch](../feng-shui/README.md#-kiểm-thử-nghiệm-thu-v11).
