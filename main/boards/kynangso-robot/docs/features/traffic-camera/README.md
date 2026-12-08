# Camera giao thông trên robot

Camera giao thông là luồng **ảnh JPEG cập nhật theo chu kỳ**. Robot không phát
âm thanh, không lưu ảnh và không dùng pipeline video HLS của Live TV.

## Dùng bằng giọng nói

Hỏi theo địa chỉ hoặc vị trí, ví dụ:

- “Mở camera ở đường Nguyễn Huệ.”
- “Có camera nào gần phường Bến Thành?”
- “Cho tôi xem camera tại giao lộ Nguyễn Huệ và Lê Lợi.”
- “Tìm camera ở địa chỉ 28 Phạm Hồng Thái.”

MCP tìm trong danh mục camera và metadata trực tuyến. Nếu chỉ có một kết quả,
robot mở ngay. Nếu có nhiều kết quả, robot hiện tối đa 10 lựa chọn trên TFT,
5 dòng mỗi lượt. Trong tối đa 7 giây:

| Thao tác | Kết quả |
| --- | --- |
| Chạm một lần | Chọn dòng kế tiếp; danh sách tự cuộn khi cần |
| Chạm đôi | Xác nhận camera đang chọn |
| Nhấn giữ | Hủy việc chọn |

Nếu danh sách hết giờ, hãy tìm lại với tên đường/phường cụ thể hơn. Có thể yêu
cầu MCP dừng camera, kiểm tra trạng thái hoặc mở camera khác sau khi dừng phiên
đang chạy.

## Nội dung hiển thị

- TFT dùng khung ảnh đã có của Live TV, kèm tên camera và vị trí.
- OLED phụ hiện tên camera, địa điểm, chu kỳ cập nhật và chất lượng ảnh trong
  15 giây. Sau đó nó tự trở về nội dung trước đó.
- Ảnh tối đa 240×240 và 120 KiB; chu kỳ mặc định lấy từ cấu hình MCP, trong
  khoảng 3–30 giây. Chất lượng mặc định là bình thường; MCP có thể ghi đè cho
  riêng một yêu cầu.
- Không có tiếng, ghi hình, lưu ảnh lên SD hay phân tích ảnh trên ESP32.

## Dừng và ưu tiên màn hình

Chạm đôi khi đang xem để dừng; khi robot vào trạng thái nghe lệnh (`LISTENING`)
do wakeword, firmware cũng dừng camera trước khi tiếp tục hội thoại. MCP
`traffic_camera_stop` thu hồi quyền tải ảnh. Mất WSS, lỗi tải liên tiếp hoặc
phiên hết hạn sẽ gỡ ảnh và trả màn hình về giao diện robot. Live TV, audio,
OLED alarm và các overlay ưu tiên cao tiếp tục do controller hiện có quản lý.

## Giới hạn tài nguyên và bảo mật

- Một phiên camera mỗi robot; mỗi worker có stack PSRAM 6 KiB và buffer JPEG
  PSRAM 120 KiB. Ảnh decode tối đa 240×240; firmware từ chối kích thước,
  content type, session ID hoặc URL khác contract.
- Robot chỉ tải HTTPS từ endpoint snapshot cùng host dịch vụ. Token capability
  ngẫu nhiên ngắn hạn nằm trong header `Authorization`; không nhận URL tùy ý từ
  câu nói hoặc metadata camera.
- Backend ghép camera ID đã kiểm tra vào CDN cố định, giới hạn kích thước nguồn,
  thu nhỏ ảnh trước khi gửi và thu hồi token khi robot disconnect/đổi credential.
- Phiên tự hết hạn khi không có yêu cầu trong 90 giây hoặc tới giới hạn cứng
  30 phút. Backend không lưu frame.

## Kiểm tra trước khi nghiệm thu

Build firmware board `kynangso-robot`, sau đó kiểm tra camera đơn/nhiều kết quả,
cuộn và timeout lựa chọn, đúng ảnh/tên/vị trí, chu kỳ ảnh, OLED phục hồi sau
15 giây, dừng bằng chạm đôi/wakeword/MCP, mất WSS, ảnh lỗi và không tranh TFT với
Live TV/audio. Việc build không thay cho xác nhận trên robot thật.

Kế hoạch nghiệm thu và ý tưởng MCP nâng cao nằm tại [PLAN.md](PLAN.md). Tài liệu
backend tương ứng: `xiaozhi-kynangso-services/docs/features/traffic-camera/PLAN.md`.
