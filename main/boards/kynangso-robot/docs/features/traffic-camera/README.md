# 📷 Xem camera giao thông trên robot

> **Trạng thái (09/12/2026):** Chủ robot xác nhận các chức năng camera khác Vision
> hoạt động tốt. Vision đã tắt ở backend production nên không gửi ảnh tới OpenAI
> API. Firmware 2.5.5 đã build phần tối ưu chu kỳ snapshot; bản build này chưa
> được flash để đo thực tế. Đợt camera hiện tại khép lại theo xác nhận của chủ robot.

Robot có thể tìm camera giao thông theo địa điểm, mở ảnh cập nhật định kỳ trên TFT
và đọc thông tin camera trên OLED phụ. Đây là luồng **ảnh tĩnh JPEG làm mới theo
chu kỳ**, không phải video trực tiếp.

## 🚀 Dùng nhanh bằng giọng nói

Hãy nêu địa điểm càng cụ thể càng tốt:

| Bạn có thể nói | Robot sẽ làm gì |
| --- | --- |
| “Mở camera ở đường Nguyễn Huệ.” | Tìm camera khớp với tên đường. |
| “Có camera nào gần phường Bến Thành?” | Tìm theo phường/xã hoặc khu vực. |
| “Cho tôi xem camera tại giao lộ Nguyễn Huệ và Lê Lợi.” | Tìm theo tên giao lộ. |
| “Tìm camera ở địa chỉ 28 Phạm Hồng Thái.” | So khớp địa chỉ và các bí danh trong danh mục. |

Backend trả tối đa 10 kết quả phù hợp. Một kết quả sẽ được mở ngay; nếu có nhiều
kết quả, danh sách chọn được giữ trên TFT tối đa **30 giây** để bạn kịp xem và
điều hướng. Robot hướng dẫn bằng giọng nói ngay trong lúc danh sách vẫn hiện trên
TFT. Khi bạn chạm đôi để chọn, backend tự mở camera; không cần gọi thêm lệnh MCP.
Robot chỉ đưa vào kết quả camera được nguồn dữ liệu xác nhận đang trực tuyến.

## 👆 Chọn camera trên TFT

Trên màn hình 240 px, danh sách hiển thị 4 camera cùng lúc với tên và địa điểm
được dành đủ chiều cao. Màn hình lớn có thể hiện thêm dòng. Chạm đơn chuyển lựa
chọn và cuộn danh sách theo camera đang chọn; chỉ số `k/N` giúp biết vị trí.

| Thao tác | Kết quả |
| --- | --- |
| Chạm một lần | Chuyển tới camera kế tiếp và cuộn danh sách. |
| Chạm đôi | Ngắt phần robot đang đọc danh sách, xác nhận lựa chọn và mở ảnh camera. |
| Nhấn giữ | Hủy việc chọn. |
| Không thao tác trong 30 giây | Hủy danh sách và chờ yêu cầu mới. |

Nếu hết giờ hoặc kết quả chưa đúng, hãy hỏi lại bằng tên đường, giao lộ hoặc
phường/xã cụ thể hơn.

Sau khi chọn, robot dừng lời đọc danh sách và chuyển sang ảnh. Hiện phân tích mật
độ bằng Vision đang tạm tắt ở backend; câu hỏi này không gửi ảnh tới OpenAI API.
Tìm kiếm, chọn, xem ảnh và các thao tác camera còn lại vẫn hoạt động bình thường.

## 🖥️ Robot hiển thị gì?

- **TFT:** chỉ hiện ảnh camera, không phủ tên/vị trí lên khung hình; ảnh được làm
  mới theo chu kỳ đã chọn.
- **Chu kỳ:** mặc định MCP đã lưu áp dụng khi mở phiên camera mới; phiên đang mở
  giữ thiết lập ban đầu. Firmware canh lần lấy ảnh kế tiếp theo thời điểm bắt đầu
  lần trước, nên thời gian tải/giải mã không bị cộng thêm nguyên một chu kỳ nữa.
  Nguồn camera và mạng vẫn có thể làm ảnh mới tới chậm hơn mức đã chọn.
- **OLED phụ:** tên camera, tên đường/địa điểm, chu kỳ cập nhật và chất lượng ảnh
  trong 15 giây. Tên camera và địa điểm dài đều tự chạy ngang; nhịp cập nhật của
  phần này nhanh hơn để đọc đủ thông tin. Sau đó OLED trở về nội dung trước đó.
- **Âm thanh:** không phát âm thanh từ camera.

### 🛠️ Nếu TFT đen hoặc chưa có ảnh

Firmware kiểm tra HTTP status, kích thước body và cấu trúc JPEG thực tế. Không
dựa vào `Content-Type` để chấp nhận ảnh, vì một số proxy không gửi header này và
ESP-IDF API đọc nhầm request header nếu dùng `esp_http_client_get_header()`.
Nếu TFT vẫn đen, lấy log ngay sau khi mở camera: `Camera HTTP response rejected`
cho biết status/độ dài không hợp lệ; `Camera JPEG validation failed` cho biết body
đã tải về nhưng không phải JPEG baseline trong giới hạn màn hình.

### Luồng từ câu hỏi đến ảnh

```mermaid
flowchart LR
    A[Lời nói] --> B[MCP tìm địa điểm]
    B --> C{Số kết quả}
    C -->|Một| D[Mở camera]
    C -->|Nhiều| E[Robot thoại, TFT hiện danh sách]
    E --> F[Chạm đôi xác nhận]
    F --> D
    D --> G[Backend cấp phiên ảnh]
    G --> H[Robot tải JPEG]
    H --> I[Hiển thị trên TFT]
```

Nếu chỉ có một kết quả, bước chọn được tự động bỏ qua. Khi có nhiều kết quả,
MCP không chờ thao tác; robot tiếp tục thoại, còn backend tự mở phiên sau khi
người dùng xác nhận camera trên TFT. Camera chưa xác nhận trực tuyến không được
đưa vào danh sách của robot.

## 🧭 Điều khiển phiên camera

Các MCP dùng cho luồng này:

| MCP | Công dụng |
| --- | --- |
| `traffic_camera_search` | Tìm theo địa điểm và mở ngay hoặc yêu cầu chọn trên TFT. |
| `traffic_camera_play` | Mở camera đã chọn theo mã camera hợp lệ. |
| `traffic_camera_status` | Kiểm tra phiên camera hiện tại. |
| `traffic_camera_stop` | Dừng tải ảnh và đóng phiên. |

Chạm đôi, yêu cầu dừng qua MCP, mở Live TV hoặc mở media khác sẽ kết thúc phiên
camera để nhường TFT. Gọi wakeword và trao đổi thoại không tự dừng camera; nhờ vậy
bạn có thể hỏi về ảnh đang xem và robot vẫn giữ hình trên màn hình. Có thể yêu cầu
mở camera mới ngay sau khi dừng: firmware xếp phiên mới chờ tác vụ tải ảnh cũ dọn xong, backend
thay capability cũ bằng session mới; lệnh dừng cũ chỉ tác động đúng session ID cũ.
Nếu WSS bị ngắt, ảnh tải lỗi lặp lại hoặc phiên hết hạn, robot cũng dọn ảnh và
quay về giao diện robot.

## 🪶 Giới hạn tài nguyên và quyền riêng tư

- Mỗi robot chỉ có một phiên camera. Ảnh được giới hạn tối đa **240×240 px** và
  **120 KiB**, tải vào PSRAM để giải mã; firmware không giữ lịch sử ảnh.
- Chu kỳ cập nhật do cấu hình MCP quyết định, trong khoảng **3–30 giây**.
- Robot chỉ tải ảnh HTTPS từ endpoint dịch vụ đã xác thực. Robot không nhận URL
  tùy ý từ lời nói hoặc metadata camera.
- Phiên tự hết hạn sau 90 giây không hoạt động hoặc tối đa 30 phút. Backend không
  lưu frame.
- Firmware không chạy AI phân tích giao thông; không ghi hình, không lưu ảnh lên
  flash/thẻ nhớ và không nhận diện khuôn mặt hay biển số.

## ✅ Kiểm tra và nghiệm thu

Chủ robot đã xác nhận các luồng camera ngoài Vision hoạt động tốt và khép đợt
nghiệm thu hiện tại. Vision vẫn tắt ở production. Bản sửa loader cấu hình mặc
định 3 giây trên trang admin đang chờ xác nhận sau khi tải lại trang. Danh sách
dưới đây dùng làm checklist hồi quy nếu sửa camera về sau:

1. Tìm đúng camera bằng địa chỉ, tên đường, giao lộ và phường/xã.
2. Mở được kết quả đơn; chọn đúng kết quả trong danh sách nhiều camera.
3. Xác nhận ảnh/TFT, tên/vị trí, chu kỳ ảnh và OLED tự phục hồi sau 15 giây.
4. Xác nhận wakeword/trao đổi thoại giữ ảnh và session; dừng bằng chạm đôi hoặc
   MCP, rồi xác nhận Live TV/media tiếp quản được TFT.
5. Thử Wi-Fi/WSS ngắt, ảnh lỗi và phiên hết hạn; robot phải dọn phiên an toàn.

Build thành công xác nhận mã nguồn biên dịch được, không thay thế thử nghiệm trên
thiết bị. Xem [kế hoạch nghiệm thu và mở rộng](PLAN.md). Kế hoạch backend nằm tại
`xiaozhi-kynangso-services/docs/features/traffic-camera/PLAN.md`.
