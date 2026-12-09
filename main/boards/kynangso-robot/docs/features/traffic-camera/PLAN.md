# 🚦 Camera giao thông — nghiệm thu và kế hoạch mở rộng

> **Tình trạng hiện tại — 09/12/2026**
> Backend MCP/WSS và phân tích ảnh một frame đã triển khai. OpenAI API hiện trả
> 429 do tổ chức hết prepaid credit (đã xác nhận từ dashboard do chủ robot gửi).
> Firmware giữ camera trong lúc robot nghe/trả lời và căn chu kỳ snapshot từ lúc
> bắt đầu lấy ảnh để tránh cộng thêm trọn chu kỳ sau xử lý. Bản mới đã build;
> còn cần flash và đo trên robot thật. Tổng quan tuyến A → B vẫn là kế hoạch.

Tài liệu này tách rõ ba việc: **đã tích hợp**, **còn phải thử trên robot** và
**ý tưởng cần thiết kế tiếp**. Hướng dẫn sử dụng nhanh nằm trong
[README camera giao thông](README.md).

## 🧭 Trạng thái theo phần

| Phần | Trạng thái | Ghi chú |
| --- | --- | --- |
| MCP tìm kiếm và điều khiển | ✅ Đã tích hợp | Tìm địa chỉ/đường/giao lộ/phường; mở, xem trạng thái, dừng. |
| Backend cấp ảnh | ✅ Đã deploy | Cấp phiên ảnh HTTPS có giới hạn và tự hết hạn. |
| Firmware TFT/OLED | ✅ Đã build | TFT hiện JPEG; OLED hiện metadata rồi tự phục hồi. |
| Nghiệm thu thiết bị | ⏳ Còn chờ | Cần flash và kiểm tra cảm ứng, WSS, ảnh, PSRAM, handoff. |
| Phân tích ảnh một camera | ✅ Backend đã tích hợp | Chỉ gọi theo yêu cầu; cần credit API để nhận kết quả. Firmware giữ ảnh trong hội thoại. |
| Tổng hợp tuyến A → B | 🗺️ Lên kế hoạch | Chạy tại backend; không đưa mô hình vào ESP32. |

## ✅ Checklist nghiệm thu trên robot

### 🔎 Tìm và chọn

- [ ] Tìm theo tên camera, địa chỉ, tên đường, giao lộ và phường/xã.
- [ ] Kết quả MCP chỉ gồm camera có trạng thái `UP`; không đưa camera offline hoặc
      không rõ trạng thái từ catalog vị trí vào picker.
- [ ] Một kết quả mở đúng camera ngay.
- [ ] Nhiều kết quả hiện danh sách tối đa 10 mục; chạm đơn cuộn và chạm đôi chọn.
- [ ] Robot thoại hướng dẫn ngay khi danh sách đang hiện; chạm đôi tự mở camera,
      không cần gọi thêm MCP.
- [ ] Danh sách chờ tối đa 30 giây và giữ trên TFT khi robot đang thoại.
- [ ] Nhấn giữ hoặc hết 30 giây hủy chọn, không để lại overlay.
- [ ] Kết quả rỗng, robot offline hoặc thiếu quyền được báo rõ; robot không bị treo.

### 🖼️ Hình ảnh và vòng đời

- [ ] TFT hiện ảnh camera không phủ chữ; ảnh được cập nhật theo chu kỳ đã phân giải.
- [ ] HTTP 200 với JPEG hợp lệ được hiển thị kể cả khi response không có
      `Content-Type`; status, độ dài và dữ liệu JPEG sai vẫn bị loại.
- [ ] OLED hiện tên/vị trí/chu kỳ/chất lượng, chạy ngang tên đường dài; trở về nội dung trước sau 15 giây.
- [ ] Chạm đôi, MCP stop và chuyển sang Live TV/media dừng camera; wakeword/thoại giữ ảnh để hỏi về camera đang mở.
- [ ] WSS mất kết nối, backend restart, token hết hạn hoặc ảnh lỗi đều dọn phiên.
- [ ] Không để camera worker xóa nội dung do Live TV, hội thoại hoặc lớp ưu tiên cao.

### 📊 Tài nguyên và độ bền

- [ ] Ghi nhận heap/PSRAM, CPU, thời gian tải ảnh và băng thông trong lúc xem.
- [ ] Chạy liên tục ít nhất 30 phút; không tăng dần bộ nhớ hoặc phát sinh worker mồ côi.
- [ ] Thử ít nhất hai vòng mở/dừng/reconnect và kiểm tra âm thanh/hội thoại vẫn bình thường.

## 🗺️ Mở rộng MCP — đang lên kế hoạch

Hai ý tưởng dưới đây giúp robot trả lời **tình hình giao thông**, không chỉ mở
camera. Phân tích phải thực hiện tại backend; robot chỉ nhận kết luận ngắn gọn và
hiển thị ảnh/nhãn khi phù hợp.

### 1. 🚗 Ước lượng mức đông tại một điểm

Dự kiến MCP `traffic_camera_analyze` nhận camera hiện chọn hoặc tìm camera theo
địa điểm, lấy một ảnh mới và trả nhãn:

| Nhãn dự kiến | Ý nghĩa |
| --- | --- |
| **Thông thoáng** | Ít xe, dòng xe đang di chuyển. |
| **Khá đông** | Nhiều xe hơn bình thường nhưng vẫn lưu thông. |
| **Ùn ứ nhẹ** | Xe dồn lại hoặc di chuyển chậm. |
| **Kẹt nghiêm trọng** | Mật độ cao, dòng xe gần như đứng yên trong ảnh. |
| **Chưa đủ dữ liệu** | Ảnh cũ, tối, mưa, che khuất hoặc góc nhìn không phù hợp. |

Kết quả cần kèm thời điểm ảnh, độ tin cậy và giới hạn góc nhìn. Một ảnh đơn lẻ
không đủ để kết luận tình trạng kéo dài hay đưa ra ETA chính xác. Trước khi làm,
cần chốt quyền sử dụng ảnh, dịch vụ/model, chi phí, latency và chính sách không
lưu ảnh. Không nhận diện biển số, khuôn mặt hay danh tính.

### 2. 🛣️ Tóm tắt camera dọc tuyến A → B

Dự kiến MCP `traffic_route_camera_overview` sẽ:

1. Xác định điểm A và B, rồi lấy một tuyến đường từ nhà cung cấp được duyệt.
2. Tìm các camera gần tuyến, ưu tiên camera trên cùng đường/giao lộ và cùng
   phường/xã; loại camera nhìn ngược hướng nếu metadata cho phép.
3. Phân tích một số ảnh mới ở backend, sau đó trả danh sách camera, thời điểm,
   nhãn giao thông và mức độ bao phủ.
4. Báo **Chưa đủ dữ liệu** nếu camera quá thưa, ảnh cũ hoặc góc quan sát không
   đại diện cho đoạn đường.

Không suy ra tình hình cả tuyến từ một camera. Trước khi triển khai cần chọn
nguồn geocoding/routing, ngưỡng khoảng cách, giới hạn số camera và ngân sách ảnh.

## 🔐 Nguyên tắc giữ nguyên khi mở rộng

- Không chuyển tải ảnh lớn hoặc chạy inference trên ESP32.
- Không cấp URL tùy ý cho robot; backend chỉ dùng camera ID đã kiểm tra.
- Phản hồi cần nêu rõ ảnh chụp lúc nào và khi nào dữ liệu không đủ.
- Giới hạn số ảnh, thời gian chờ, bộ nhớ, chi phí và tần suất gọi MCP.
- Bảo đảm stop, timeout và chuyển màn hình luôn giải phóng phiên đang chạy.

## 📚 Tài liệu liên quan

- [Hướng dẫn dùng camera trên robot](README.md)
- Kế hoạch backend: `xiaozhi-kynangso-services/docs/features/traffic-camera/PLAN.md`
- Kế hoạch Live TV dùng để đối chiếu vòng đời hiển thị: [Live TV PLAN](../live-tv/PLAN.md)
