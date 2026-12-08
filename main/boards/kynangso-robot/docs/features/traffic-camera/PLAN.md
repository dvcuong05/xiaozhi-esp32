# Camera giao thông — kế hoạch nghiệm thu và mở rộng

## Trạng thái

MCP search/play/status/stop, WSS snapshot capability, danh sách chọn trên TFT,
hiển thị ảnh và metadata OLED đã được tích hợp vào source backend và firmware.
Việc build firmware đang được xác minh; nghiệm thu phần cứng còn mở. Không coi
việc source đã có hoặc build thành công là bằng chứng robot thật hoạt động.

## Checklist nghiệm thu

### Tìm và chọn

- [ ] Tìm theo tên camera, địa chỉ, tên đường, giao lộ và phường/xã.
- [ ] Một kết quả tự mở đúng camera.
- [ ] Nhiều kết quả hiện danh sách, chạm đơn cuộn qua cả trang, chạm đôi chọn.
- [ ] Nhấn giữ hoặc hết 7 giây hủy lựa chọn và dọn overlay.
- [ ] Yêu cầu với robot offline/không có quyền trả lỗi rõ, không làm robot bận.

### Hiển thị và vòng đời

- [ ] TFT hiện đúng ảnh, tên và vị trí; ảnh cập nhật theo chu kỳ đã phân giải.
- [ ] OLED hiện camera, địa điểm, chu kỳ và chất lượng; sau 15 giây trở về mode cũ.
- [ ] Chạm đôi dừng ảnh; wakeword vào `LISTENING` dừng ảnh trước khi hội thoại.
- [ ] MCP status/stop đúng; đổi Live TV/audio không tạo hai lớp tranh TFT.
- [ ] Rút Wi-Fi/WSS, ảnh lỗi, token hết hạn và backend restart đều kết thúc phiên.
- [ ] Theo dõi heap/PSRAM, tải CPU, thời gian tải ảnh và log lỗi trong 10–30 phút.

## MCP nâng cao — chưa triển khai

### Nhận định mật độ giao thông từ ảnh

Thực hiện inference ở backend sau khi chọn một camera. Kết quả có thể dùng nhãn
**Thông thoáng**, **Khá đông**, **Ùn ứ nhẹ**, **Kẹt nghiêm trọng**, **Chưa đủ dữ
liệu**. Phản hồi phải kèm thời điểm ảnh và giới hạn góc nhìn; ảnh cũ, tối, mưa,
che khuất hoặc thiếu góc quan sát sẽ trả “Chưa đủ dữ liệu”. Không chạy mô hình
trên ESP32 và không nhận diện biển số, khuôn mặt hoặc danh tính. Cần chốt quyền
nguồn, latency/chi phí và chính sách không lưu ảnh trước khi implement.

### Tóm tắt camera dọc tuyến A → B

Backend sẽ cần geocode A/B, chọn tuyến, ghép các camera có tọa độ và hướng nhìn
phù hợp, rồi truy vấn một số lượng nhỏ ảnh gần tuyến. MCP trả theo từng camera
với thời điểm, tình trạng (nếu đã phân tích) và coverage; không suy ra ETA hoặc
đại diện cả tuyến từ một camera. Cần quyết định nguồn định tuyến/geocoding,
ngưỡng khoảng cách, giới hạn số camera và cách xử lý camera nhìn sai hướng trước
khi triển khai.
