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
| `feng_shui` | Kua, nhóm mệnh, bốn hướng và ghi chú tùy chọn | Thẻ phong thủy Bát Trạch |

Firmware giữ event numerology cũ để tương thích. Cả hai đều dùng chung một view,
timer 30 giây và luồng phục hồi giao diện. Thẻ không tạo task hoặc buffer lớn mới.

## 🗣️ Hành vi hội thoại

- Câu hỏi rõ “thần số học” chọn nhánh `numerology`.
- Câu hỏi về hướng hợp mệnh/phong thủy Bát Trạch chọn `feng_shui`.
- “Xem bói vui” chung chung thì hỏi người dùng muốn loại nào, không đoán.
- Bói bài/tử vi tổng quát chưa hỗ trợ. Có thể thêm làm nhánh mới sau khi chốt
  cách xem và giới hạn nội dung; không cần MCP riêng cho từng nhánh.

## ✅ Trạng thái kiểm chứng

Chủ robot đã xác nhận thần số học chạy ổn. Nhánh phong thủy đã được triển khai ở
backend, backend production đã cập nhật, và firmware ESP32-S3 build thành công.
Còn cần flash và nghiệm thu giọng đọc/bố cục TFT trên robot thật.
