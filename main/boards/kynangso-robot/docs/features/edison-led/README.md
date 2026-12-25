# Đèn Edison

| Nhìn từ trước robot | Màu | Tín hiệu |
| --- | --- | --- |
| Bên trái người nhìn | Vàng cam | GPIO19 |
| Bên phải người nhìn | Xanh dương | GPIO47 |

Xem [sơ đồ đấu dây](../../circuit_diagram.png). Hai tín hiệu kích mức cao.
Với thanh LED, dùng driver phù hợp với tải và nguồn của thanh. GPIO19 dùng chung
chức năng USB D−, nên nạp và đọc console qua USB–UART. Xác nhận mức logic của
GPIO47 theo biến thể ESP32‑S3 trước khi chọn driver.

## Sử dụng

Trong **Dashboard → Biểu cảm robot → Gương mặt & cảm xúc**, bật
**Công tắc tổng** trong bảng **Đèn Edison**. Mặc định tắt, lựa chọn được nhớ
sau khi khởi động lại. Khi tắt tổng, hai ngõ ra về mức thấp và timer hiệu ứng
dừng. Hai công tắc theo màu lưu riêng và quyết định đèn nào được phép tham gia
hiệu ứng. Bật lại công tắc tổng giữ nguyên lựa chọn từng màu.

| Tín hiệu | Hiệu ứng |
| --- | --- |
| Khởi động, chờ kết nối | Vàng cam nhịp thở |
| Rảnh | Vàng cam nhịp thở nhẹ |
| Đang nghe | Xanh dương nhịp thở |
| Đang nói | Vàng cam nhịp nhanh, xanh dương sáng nhẹ |
| Vui hoặc chạm | Hai màu luân phiên |
| Buồn, suy nghĩ hoặc buồn ngủ | Xanh dương nháy ngắn |
| Giận hoặc lỗi nghiêm trọng | Vàng cam nháy |
| Rẽ khi dùng joystick | Rẽ trái theo hướng robot: xanh dương. Rẽ phải: vàng cam. Xi nhan ưu tiên trong lúc rẽ rồi trả về chế độ đang chạy. |
| Dừng qua lệnh Stop hoặc giữ cảm biến chạm | Hai đèn nháy cùng lúc |
| Interlock chặn hướng lái hoặc cảm biến buộc motor dừng | Chạy mode cảnh báo nguy hiểm 3 giây rồi trở lại mode đã chọn; dùng xanh dương nếu vàng cam đang tắt |
| Hiếu động | Đèn đổi theo nhịp tiến, lùi và báo bên rẽ |
| Dancing | Hai màu thay phiên theo từng bước nhảy, nghỉ giữa các nhịp |
| Tự khám phá | Vàng cam và xanh dương luân phiên nhẹ; mắt tò mò, vui vẻ hoặc ngạc nhiên theo đường thoáng, nhịp chuyển động và vật cản/mép |

## Hành vi nhanh

Trong **Dashboard → Chuyển động → Hành vi nhanh**, chọn **Tự khám phá** để
robot dò tìm bằng biểu cảm, đèn và các nhịp motor ngắn. Ở chế độ cảm biến trước,
motor luân phiên đoạn tiến ngắn, cung rẽ, nhún lùi-tiến và lắc trái-phải; mặt
đổi từ tò mò sang vui vẻ theo nhịp, rồi biểu cảm ngạc nhiên khi gặp vật cản.
Mắt cũng phản ứng theo số đo khoảng cách và trạng thái tránh mép. Hành vi yêu
cầu VL53L0X sẵn sàng
và interlock khoảng cách đã bật; nếu cảm biến chĩa xuống mặt bàn thì phải hiệu
chuẩn trước. Một cảm biến chỉ giám sát được hướng đang chĩa tới. Chọn **Dừng
hành vi**, lái joystick hoặc nói **“Dừng robot”** để kết thúc sớm. Chi tiết cấu
hình và giới hạn xem [tài liệu VL53L0X](../distance-safety/README.md).

Khẩu lệnh “Robot tự khám phá đi” dùng `self.robot.be_lively` với
`mode=explore`. Lệnh chỉ bắt đầu khi bảo vệ bật, có số đo mới và điều kiện
hiệu chuẩn phù hợp; nếu thiếu robot trả lý do qua MCP. Một VL53L0X không nhận
diện loại vật thể hay hướng trái/phải; robot chỉ suy luận theo khoảng cách trên
trục cảm biến. Nếu cảm biến liên tục chặn lệnh tiến hoặc motor từ chối lệnh,
routine dừng thay vì quay vòng không phản hồi.
“Hiếu động” vẫn dùng `mode=lively`. Các đèn chỉ tham gia khi công tắc tổng và
màu tương ứng đang bật. Hết hành vi, đèn quay về chế độ đã chọn.

`GET /api/edison` đọc trạng thái. `POST /api/edison` nhận JSON
`{"enabled":true}` hoặc `{"enabled":false}`, và các trường tùy chọn
`warm_enabled`, `cool_enabled` để điều khiển từng đèn. MCP user-only
`self.robot.edison` nhận `mode` là `on`, `off`, `warm`, `cool` hoặc
`celebrate`, cùng các chế độ dưới đây. Chế độ thử hoạt động khi đèn đang bật.

## Điều khiển bằng giọng nói

Trợ lý dùng trường `led_mode` trên công cụ `self.robot.set_emotion` hiện có
để giữ nguyên số lượng công cụ hội thoại. Khi đèn đang tắt, bật bằng
“Bật đèn Edison” (`on`) trước khi chọn chế độ. “Tắt hẳn đèn Edison” (`off`)
tương đương tắt công tắc tổng trên Dashboard. “Tắt đèn vàng cam” (`warm_off`)
và “Tắt đèn xanh dương” (`cool_off`) chỉ tắt một đèn. Bật lại từng đèn bằng
`warm_on` hoặc `cool_on`. “Cho đèn về tự động” (`auto`) khôi phục
tín hiệu trạng thái và biểu cảm.

| Khẩu lệnh | Mã | Hiệu ứng |
| --- | --- | --- |
| Bật chế độ cảnh sát 1 | `police` | Vàng cam và xanh dương chớp luân phiên |
| Bật chế độ cảnh sát 2 | `burst` | Hai đèn chớp đồng thời ba lần, nghỉ 600 ms rồi lặp |
| Bật đèn chớp nhanh liên tục | `strobe` | Cả hai đèn bật 100 ms, tắt 100 ms rồi lặp |
| Bật đèn chớp đôi luân phiên | `double` | Vàng cam chớp hai lần, xanh dương chớp hai lần, rồi nghỉ |
| Bật đèn chớp ba luân phiên | `triple` | Vàng cam chớp ba lần, xanh dương chớp ba lần, rồi nghỉ |
| Bật đèn chạy quét | `sweep` | Vàng cam → cả hai → xanh dương → nghỉ, mô phỏng quét bằng hai đèn |
| Bật đèn cảnh báo nguy hiểm | `hazard` | Vàng cam nháy theo chu kỳ |
| Cho đèn chớp theo nhạc | `music` | Độ sáng theo mức tín hiệu PCM đang phát, tắt ánh sáng khi không còn khung nhạc |
| Bật đèn song tấu theo nhạc | `duet` | Vàng cam theo âm trầm, xanh dương theo âm cao |
| Robot ơi, bạn ở đâu? | `find` | Hai đèn sáng luân phiên trong 15 giây rồi nhường lại cho chế độ trước |
| Bật đèn ngủ | `night` | Vàng cam sáng nhẹ |
| Bật đèn định vị | `beacon` | Xanh dương nháy thưa |

Trong bảng **Khẩu lệnh và hiệu ứng đèn**, bấm **Phát thử** để chạy chế độ ngay
trên robot. Bấm **Về tự động** để kết thúc. API nhận riêng trường
`mode`, ví dụ `{"mode":"burst"}`.

Chế độ nhạc dùng khung PCM mà robot đã đưa cho hiển thị và tính mức âm lượng,
không mở mic hoặc chạy bộ phân tích nhịp riêng. Hoạt động với các luồng nhạc
có khung PCM qua đường này. Chế độ đã chọn được lưu và giữ đến khi chọn chế độ
khác. Tắt công tắc tổng sẽ dừng hiệu ứng, bật lại sẽ chạy tiếp chế độ đã lưu.
Sau khi khởi động lại, robot dùng chế độ đã lưu nếu công tắc tổng đang bật.

## Pomodoro im lặng

Trong **Lịch cá nhân → Pomodoro**, chọn **Im lặng · báo chuyển phiên bằng đèn
Edison**. Bạn cũng có thể nói “Bắt đầu Pomodoro im lặng”; MCP
`self.time.timer` nhận `{"op":"pomodoro","silent":true}`.
Đèn xanh sáng nhẹ lúc tập trung, vàng cam lúc nghỉ. Khi bắt đầu, đổi pha hoặc
hoàn tất, hai đèn sáng ngắn cùng lúc. Tạm dừng, kết thúc hoặc hết phiên trả
đèn về chế độ đã chọn. Báo thức và nhắc việc riêng vẫn dùng âm báo của chúng.
Bật công tắc tổng Edison trước nếu muốn nhận tín hiệu đèn.

**Song tấu** dùng các dải tần từ visualizer có sẵn cho nhạc hỗ trợ phân tích.
Nếu không có khung phổ mới, đèn tắt. Chế độ này không mở mic hoặc tạo FFT thứ hai.

Firmware dành LEDC timer 1 và kênh 1–2 cho đèn, riêng với đèn nền TFT
và driver motor. Timer hiệu ứng chạy mỗi 50 ms khi bật, đọc trạng thái
và cập nhật PWM. Luồng đèn không phát lệnh chuyển động.
Xi nhan lấy hướng từ cùng phép tính mà joystick dùng để điều khiển bánh.
Đi thẳng hoặc thả joystick kết thúc xi nhan. Khi mất kết nối, xi nhan tự hết
theo hạn lệnh motor. Công tắc tổng và công tắc từng màu vẫn có hiệu lực.
