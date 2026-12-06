# VL53L0X · Cảm biến khoảng cách và di chuyển an toàn

> Firmware KyNangSo dùng một cảm biến ToF VL53L0X để đo vùng trước hoặc vùng
> mặt bàn. Đây là lớp hỗ trợ giảm va chạm/rơi mép, không thay thế giám sát người
> dùng hay công tắc dừng vật lý.

## Đấu nối

| VL53L0X | ESP32-S3 KyNangSo |
| --- | --- |
| SDA | GPIO42 |
| SCL | GPIO41 |
| VCC/VIN | 3,3 V |
| GND | GND chung |

Firmware chạy I²C 100 kHz trên `I2C_NUM_0`. OLED phụ dùng `I2C_NUM_1`, vì vậy
hai thiết bị không dùng chung bus. Đảm bảo module tương thích mức logic 3,3 V;
không cấp 5 V theo nhãn VIN nếu chưa xác nhận mạch chuyển mức của chính module.
Ưu tiên breakout có điện trở kéo lên SDA/SCL; nếu bus không ổn định, bổ sung
điện trở kéo lên phù hợp về 3,3 V theo module đang dùng.

## Chọn hướng lắp

Trong **Dashboard → Chuyển động → Cảm biến khoảng cách & an toàn**, chọn đúng
hướng cảm biến. Một cảm biến chỉ quan sát được vùng mà nó đang chĩa tới; không
thể đồng thời nhìn vật cản phía trước và mặt bàn phía dưới.

| Chế độ | Cách đặt | Hành vi khi bật bảo vệ |
| --- | --- | --- |
| **Chĩa về trước · tránh vật cản** | Cảm biến hướng theo chiều tiến của robot | Chặn lệnh có thành phần tiến khi có vật cản hoặc số đo mất/cũ. Lùi vẫn khả dụng để thoát; routine **Tự khám phá** lùi trước rồi mới xoay khi đường được xác nhận thông thoáng. |
| **Chĩa xuống · bảo vệ mép** | Cảm biến nhìn xuống mặt phẳng để đo khoảng cách nền | Bấm **Hiệu chuẩn mặt bàn** khi robot đứng yên trên vùng phẳng. Chỉ mẫu đo hợp lệ vượt ngưỡng mới xác nhận mép. Khi xác nhận, routine lùi thẳng rồi giữ mode ở trạng thái dừng chờ người dùng tự đổi hướng. Khi mẫu không hợp lệ hoặc lỗi I²C, khóa mọi hướng chuyển động. |

Ngưỡng vật cản mặc định 180 mm, có thể chỉnh 80–1000 mm. Biên nhận diện mép
bàn mặc định 100 mm, chỉnh 30–500 mm. Hiệu chuẩn lấy nhiều mẫu liên tiếp và
từ chối khi các mẫu không ổn định. Đổi sang chế độ mặt bàn cần hiệu chuẩn lại.

## Cách bảo vệ hoạt động

- Cấu hình được lưu trong NVS (`distance_safe`). Bảo vệ mặc định tắt. Mỗi lần
  đọc là một phép đo đơn lẻ, không phải chế độ đo liên tục: khi bảo vệ tắt,
  robot lấy mẫu khoảng mỗi 3 giây và đưa VL53L0X vào standby giữa các mẫu; khi
  bảo vệ bật, chu kỳ đo là khoảng 120 ms. Bật bảo vệ hoặc hiệu chuẩn đánh thức
  tác vụ đo ngay. Standby là chế độ tiết kiệm qua phần mềm, không cắt nguồn vật
  lý; muốn tắt nguồn hoàn toàn cần nối chân XSHUT hoặc thêm mạch công tắc nguồn.
- Trong lúc hiệu chuẩn, mọi lệnh chạy bánh xe bị khóa; sau khi hiệu chuẩn cần
  chờ số đo mới trước khi dùng bảo vệ hoặc bắt đầu tự khám phá.
- Task đọc/hiệu chuẩn VL53L0X dùng stack trong SRAM nội bộ. Hiệu chuẩn ghi
  baseline vào NVS; stack nội bộ là bắt buộc vì thao tác flash tạm tắt cache và
  không an toàn khi task đang chạy bằng stack PSRAM.
- Khi bật bảo vệ, task cảm biến đọc định kỳ, lọc ba mẫu gần nhất và yêu cầu
  xác nhận qua nhiều mẫu trước khi đổi trạng thái vật cản/mép.
- Web di chuyển, joystick, routine, kịch bản và nhịp chuyển động cảm xúc đều
  đi qua interlock động cơ. Ở hướng cảm biến trước, số đo lỗi/mất/cũ chặn tiến
  nhưng vẫn cho phép lùi thoát hiểm. Ở chế độ mặt bàn, số đo lỗi/mất/cũ khóa
  mọi hướng, kể cả lùi; khi đã xác nhận mép, chỉ lùi thẳng bằng cả hai bánh
  được phép. Sau khi số đo lỗi, cờ mép cũ được xóa và vị trí hiện tại chỉ được
  phân loại lại từ mẫu hợp lệ mới; chuyển động vẫn khóa trong thời gian chờ.
  Dừng luôn được chấp nhận.
- Routine **Tự khám phá** giữ bánh chạy liên tục bằng lệnh gia hạn mỗi 100 ms;
  watchdog motor dừng bánh nếu task không gia hạn trong 260 ms. Ở hướng cảm biến
  trước, routine vẫn chạy cung quét để tránh vật cản. Ở chế độ mặt bàn, robot
  chỉ chạy thẳng ở công suất hành trình 75%, dùng xung khởi động 90% trong nhịp
  đầu để thắng lực cản của bánh, và không tự quét, pivot hay đánh lái: một cảm
  biến nhìn xuống không thể giám sát mép bên/hậu khi thân xe xoay.
- Khi một mẫu hợp lệ vượt baseline mặt bàn cộng biên mép, interlock chặn tiến
  ngay. Routine lùi thẳng tối thiểu 700 ms, có thể kéo dài từng đoạn ngắn tối đa
  1300 ms nếu mẫu hợp lệ vẫn xác nhận mép. Sau khi lùi, motor dừng nhưng routine
  và biểu cảm báo mép vẫn hoạt động để người dùng tự đặt lại hướng, dừng hành vi
  hoặc chọn mode khác; robot không tự bẻ lái gần mép vì cảm biến nhìn xuống không
  giám sát được bánh bên/hậu. Nếu số đo mất/hết hạn hoặc giao tiếp I²C lỗi, desk
  mode khóa cả tiến lẫn lùi; routine chờ mẫu hợp lệ tối đa 3 giây rồi thoát nếu
  cảm biến chưa hồi phục. Ba lỗi I²C liên tiếp khiến firmware khởi tạo lại giao
  tiếp cảm biến trong khi motor bị khóa. Đây là chốt an toàn, không phải giới
  hạn thời gian chạy thông thường. Bấm **Dừng hành vi**, điều khiển joystick hoặc
  nói **“Dừng robot”** để dừng.
- Khi có lệnh lái tay, routine khám phá được hủy trước cả khi thử áp dụng hướng
  lái. Vì vậy nếu interlock chặn hướng tiến/xoay, routine vẫn kết thúc và người
  dùng có thể kéo joystick lùi để thoát. Joystick báo riêng trường hợp bị
  interlock, cảm biến chưa sẵn sàng và lỗi động cơ thay vì báo chung là mất phản
  hồi.
- Routine tự dừng không tự tắt interlock. Nếu cảm biến mặt bàn còn báo mép, chỉ
  lùi thẳng được phép; nếu cảm biến mặt bàn không có số đo hợp lệ, mọi lệnh bánh
  đều bị chặn cho tới khi có số đo mới. Ở chế độ cảm biến trước, lùi vẫn được
  phép để thoát khỏi vùng vật cản.
- Routine cần bảo vệ bật, cảm biến sẵn sàng và (ở chế độ mặt bàn) đã hiệu chuẩn;
  khi bắt đầu, nó chờ mẫu mới tối đa 2,5 giây trong khi motor đứng yên. Cảm biến
  chĩa xuống chỉ đo mặt bàn/mép, nên robot không thể dùng số đo đó để biết vật
  thể đang ở gần phía trước; biểu cảm “tò mò” theo khoảng cách chỉ dùng ở chế độ
  cảm biến chĩa trước.
- TFT chuyển sang biểu cảm tò mò riêng: mắt lia tìm đường, nhìn gần khi vật ở
  trong khoảng 500 mm, mở lớn khi gặp vật cản/mép, nhìn xuống khi lùi và nhìn
  theo hướng pivot. Mỗi trạng thái lấy từ VL53L0X và hướng motor hiện tại;
  biểu cảm không còn chạy danh sách cảm xúc ngẫu nhiên. Một cảm biến chỉ đo
  khoảng cách trên trục đang chĩa tới, không nhận dạng danh tính vật thể hay
  biết vật nằm lệch trái/phải.
- Nếu lệnh khởi chạy bị từ chối, webserver và MCP trả lý do cụ thể như bảo vệ
  đang tắt, cảm biến chưa sẵn sàng, thiếu số đo mới, đang hiệu chuẩn, robot bận,
  hoặc TFT đang hiển thị nội dung khác.

### Truy vấn và điều khiển qua MCP

Điều khiển cảm biến dùng `self.robot.be_lively` đã có, không đăng ký thêm MCP
tool mới. Trợ lý truyền `mode=distance_safety` và một trong các `action` sau:

- Nói **“Bật bảo vệ cảm biến khoảng cách”** để bật interlock (`action=enable`),
  hoặc **“Tắt bảo vệ cảm biến khoảng cách”** (`action=disable`).
- Nói **“Bật tránh vật cản phía trước”** (`action=forward`) để chọn hướng trước
  và bật bảo vệ. Sau đó hướng module về phía trước robot.
- Nói **“Bật bảo vệ mép bàn”** (`action=desk`) để chọn hướng nhìn xuống và bật
  bảo vệ. Nếu chưa hiệu chuẩn, yêu cầu **“Hiệu chuẩn mặt bàn”** (`action=calibrate`)
  khi robot đứng yên trên vùng phẳng.
- Nếu hỏi **“Cảm biến khoảng cách đang đọc gì?”**, **“Có vật cản phía trước không?”**
  hoặc **“Robot có bật bảo vệ mép bàn không?”**, trợ lý gọi
  `self.robot.get_status` và đọc object `distance_sensor`:
  `safety_enabled`, `sensor_ready`, `reading_valid`, `mode`, `obstacle`,
  `table_edge`, `calibrated`, `calibration_state`, `range_mm`, `age_ms`, `state`,
  `message`, `obstacle_threshold_mm`, `edge_margin_mm`.
- Nói **“Robot tự khám phá đi”** để gọi `self.robot.be_lively` với
  `mode=explore`. Cảm biến có thể cần tối đa 2,5 giây để lấy mẫu mới sau khi
  vừa bật bảo vệ; trong lúc chờ motor đứng yên. Nếu số đo mất trong lúc chạy,
  routine dừng bánh, chờ cảm biến hồi phục tối đa 3 giây rồi mới tiếp tục; nếu
  không có mẫu hợp lệ, routine thoát. Ở chế độ mặt bàn, robot lùi thẳng sau khi
  mẫu hợp lệ xác nhận mép, rồi giữ mode ở trạng thái dừng chờ người dùng đổi
  hướng, điều khiển tay hoặc kết thúc hành vi.
- Lệnh `self.robot.move` và joystick vẫn bị interlock khi bảo vệ đã bật.
  `self.robot.stop` dừng ngay routine và chuyển động hiện tại.

Mỗi lần gọi `self.robot.get_status`, OLED phụ hiển thị tạm thời chế độ cảm biến,
khoảng cách đo được, tình trạng bảo vệ và kết luận (vật cản, mép bàn, an toàn
hoặc trạng thái lỗi/hiệu chuẩn). Bật bảo vệ hoặc bắt đầu hiệu chuẩn cũng đưa
thông tin lên OLED trong 15 giây, sau đó màn hình trở về trạng thái hiển thị
trước đó. Chế độ và nội dung OLED đã lưu không bị thay đổi. Nếu
OLED chưa bật hoặc chưa kết nối, luồng MCP vẫn trả trạng thái bình thường.
Thông tin cảm biến và thông báo Bluetooth trên OLED dùng chung Noto Sans 10 px
với chữ chạy để giữ dấu tiếng Việt đúng vị trí; đồng hồ vẫn dùng bitmap 5×7.

Khi interlock từ chối lệnh joystick/routine hoặc cảm biến buộc motor đang chạy
dừng, OLED phụ phủ cảnh báo có biểu tượng tam giác nhấp nháy, nguyên nhân (lỗi
cảm biến, mép bàn hoặc vật cản) và khoảng cách nếu có. Cấu hình cùng nội dung
OLED nền được giữ nguyên; khi trạng thái nguy hiểm được gỡ, nền tự hiển thị lại.
Nếu công tắc tổng Edison và ít nhất một kênh màu đang bật, đèn vàng cam chạy
mode cảnh báo nguy hiểm trong 3 giây rồi trở lại mode/hiệu ứng đã chọn. Nếu
chỉ đèn xanh dương đang bật thì cảnh báo dùng đèn đó. Đèn không tự bật để báo+lỗi khi công tắc tổng hoặc cả hai kênh đang tắt.

Trên webserver, mục **Hướng dẫn cảm biến & khẩu lệnh MCP** nằm trong phần thu
gọn và mặc định đóng. Mục này tóm tắt hai hướng lắp, nhịp đo/standby và các
khẩu lệnh chính để người dùng tra nhanh mà không chiếm diện tích dashboard.

Khi bật interlock mà cảm biến chưa có số đo mới, lệnh tiến tiếp tục bị chặn.
Chuyển sang chế độ mép bàn sẽ yêu cầu hiệu chuẩn nếu baseline chưa có; hiệu chuẩn
chỉ bắt đầu khi cảm biến sẵn sàng và chế độ đang chọn là mép bàn.

## API webserver

- `GET /api/distance`: trả cấu hình và trạng thái cảm biến.
- `POST /api/distance`: lưu `enabled`, `mode` (`forward` hoặc `desk`),
  `obstacle_threshold_mm`, `edge_margin_mm`.
- `POST /api/distance` với `{"action":"calibrate"}`: bắt đầu hiệu chuẩn mặt bàn.

## Giới hạn và bước thử an toàn

VL53L0X đo khoảng cách theo vùng nhìn hẹp. Bề mặt, góc đặt, ánh sáng môi trường,
độ phản xạ và cách lắp làm thay đổi kết quả; thông số tầm đo tối đa của nhà sản
xuất không bảo đảm cho mọi bề mặt. Một module trước đầu xe không thấy vật cản
bên hông/đằng sau; một module hướng xuống không phát hiện chướng ngại phía
trước. Vì vậy không coi đây là hệ thống chống rơi đạt chuẩn an toàn.

Trước khi chạy motor, kiểm tra dashboard báo cảm biến sẵn sàng và giá trị thay
đổi hợp lý khi đưa tay vào/ra vùng đo. Lần đầu kiểm tra interlock hãy kê bánh
khỏi mặt đất. Với chế độ mép bàn, hiệu chuẩn trên vùng phẳng, thử gần mép khi
robot được giữ chắc và có người sẵn sàng dừng. Không để **Tự khám phá** chạy
không giám sát.

Firmware đã có cấu hình, cảnh báo OLED/đèn và đường xử lý. Việc xác nhận I²C,
ngưỡng, dừng motor, nội dung cảnh báo và phục hồi hiển thị/đèn vẫn cần thử
trên board có đúng module và cách lắp này.
