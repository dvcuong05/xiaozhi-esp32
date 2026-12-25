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
| **Chĩa về trước · tránh vật cản** | Cảm biến hướng theo chiều tiến của robot | Chặn lệnh có thành phần tiến khi có vật cản hoặc số đo mất/cũ. Lùi vẫn khả dụng. Routine **Tự khám phá** đi các đoạn ngắn, đổi kiểu chuyển động ngẫu nhiên và phản hồi bằng mặt tò mò/vui/ngạc nhiên. Khi gặp vật cản, lùi 60–150 mm theo tốc độ đã cấu hình; nếu vật cản vẫn còn, thử tối đa 4 cung lùi trái/phải ngẫu nhiên. Chỉ khi cảm biến xác nhận vùng trước thông thoáng robot mới xoay theo góc mục tiêu và đi tiếp. |
| **Chĩa xuống · bảo vệ mép** | Cảm biến nhìn xuống mặt phẳng để đo khoảng cách nền | Bấm **Hiệu chuẩn mặt bàn** khi robot đứng yên trên vùng phẳng. Chỉ mẫu đo hợp lệ vượt ngưỡng mới xác nhận mép. Khi tự khám phá gặp mép, robot lùi thẳng; chỉ sau khi cảm biến xác nhận nền ổn định và đã lùi thêm mới quay đầu, tiếp tục chạy. Nếu không xác nhận được nền an toàn hoặc cảm biến lỗi I²C, robot dừng chờ. |

Ngưỡng vật cản mặc định 180 mm, có thể chỉnh 80–1000 mm. Biên nhận diện mép
bàn mặc định 100 mm, chỉnh 30–500 mm. Hiệu chuẩn lấy nhiều mẫu liên tiếp và
từ chối khi các mẫu không ổn định. Đổi sang chế độ mặt bàn cần hiệu chuẩn lại.

### 📏 Hiệu chuẩn khi cảm biến lắp thấp

1. Đặt robot đứng trên hai bánh, xa mép, trên chính mặt bàn cần dùng. Kiểm tra mắt đo hướng xuống, không bị khung hay dây che.
2. Chọn **Chĩa xuống**, bấm **Lưu cấu hình** rồi **Hiệu chuẩn mặt bàn**. Giữ nguyên robot tới khi Dashboard báo mốc mới. Firmware cần 7 mẫu hợp lệ liên tiếp trong tối đa 12 lần đo và kiểm tra độ dao động trước khi lưu trung vị.
3. Đối chiếu **Mốc bàn** và **Mép khi trên**. Ví dụ mốc 72 mm cộng biên 100 mm cho ngưỡng 172 mm. Nếu hiệu chuẩn được 18 mm thì ngưỡng là 118 mm. Không hiệu chuẩn khi đang nhấc robot lên.
4. Giữ chắc thân robot và kê bánh an toàn khi thử. Đưa một tấm phẳng ra khỏi vùng nhìn để mô phỏng mép. Kiểm tra cả khi đưa tấm phẳng trở lại.

| Dashboard | Ý nghĩa và cách xử lý |
| --- | --- |
| Cảm biến lỗi | Firmware kiểm tra địa chỉ I²C `0x29` trước khi khởi tạo. Nếu không phản hồi, kiểm tra nguồn và dây. Khi bus riêng quá hạn, firmware thử reset bus một lần và kiểm tra lại. Các lần khởi tạo cách nhau từ 0,5 đến 5 giây nếu lỗi kéo dài. |
| Lệch mốc bàn | Mẫu hợp lệ nhưng gần hơn mốc quá nhiều. Kiểm tra vật che, độ cao lắp và hiệu chuẩn lại. Robot khóa bánh, tránh tự lùi theo mốc sai. |
| Đang xác nhận | Sau gián đoạn, cần hai mẫu hợp lệ trước khi mở lại khóa ở chế độ mặt bàn. |
| Mất số đo | Xem mẫu gốc và mã lỗi. Robot không dùng lại khoảng cách cũ để cho phép di chuyển. |
| Hiệu chuẩn thất bại | Mốc cũ vẫn nằm trong NVS. Trong phiên này hãy hiệu chuẩn lại thành công trước khi chạy. |

Firmware chấp nhận mẫu dương dưới 20 mm khi cảm biến báo `RangeStatus=0`. Độ chính xác khi lắp rất gần phụ thuộc mặt phản xạ, góc và phần che quanh mắt đo. Nếu liên tục báo 0 mm hoặc lỗi quang học, thử nâng vị trí lắp và đo lại. Tăng biên mép chỉ thay đổi ngưỡng phát hiện mép.

## Cách bảo vệ hoạt động

- Có hai công tắc độc lập. Switch **Phần mở rộng tùy chọn → VL53L0X** bật/tắt
  toàn bộ phần cứng và task. Interlock **Bật interlock bảo vệ chuyển động** chỉ
  quyết định cảm biến có chặn lệnh lái hay không.
- Phần mở rộng VL53L0X mặc định tắt trong NVS `robot_ext`. Khi tắt, firmware
  không tạo task đo, không khởi tạo driver/bus I²C và không thử khởi tạo lại cảm
  biến. Có thể bật/tắt ngay trên dashboard mà không cần reboot. Cấu hình đo và
  hiệu chuẩn vẫn được lưu trong NVS `distance_safe` để dùng lại khi bật lại.
- Khi phần mở rộng bật, mỗi lần đọc là một phép đo đơn lẻ, không phải chế độ đo
  liên tục. Nếu interlock tắt, robot lấy mẫu khoảng mỗi 3 giây và đưa VL53L0X
  vào standby giữa các mẫu. Khi bật bảo vệ, thời gian nghỉ sau phép đo là 60 ms lúc đứng yên và 10 ms khi motor hoặc routine hoạt động. Chu kỳ thực tế còn gồm thời gian đo và giao tiếp I²C. Bật bảo
  vệ hoặc hiệu chuẩn đánh thức task đo ngay. Standby chỉ giảm tiêu thụ qua phần
  mềm. Muốn cắt nguồn vật lý cần nối chân XSHUT hoặc thêm mạch công tắc nguồn.
- Build chính thức có hỗ trợ VL53L0X (`CONFIG_KYNANGSO_ROBOT_VL53L0X_SUPPORT=y`)
  để người dùng có thể bật switch runtime. Build biến thể đặt Kconfig này là
  `n` sẽ không liên kết driver hoặc source cảm biến, switch bị khóa và API báo
  cảm biến chưa được hỗ trợ.
- Trong lúc hiệu chuẩn, mọi lệnh chạy bánh xe bị khóa; sau khi hiệu chuẩn cần
  chờ số đo mới trước khi dùng bảo vệ hoặc bắt đầu tự khám phá.
- Task đọc/hiệu chuẩn VL53L0X dùng stack trong SRAM nội bộ. Hiệu chuẩn ghi
  baseline vào NVS; stack nội bộ là bắt buộc vì thao tác flash tạm tắt cache và
  không an toàn khi task đang chạy bằng stack PSRAM.
- Khoảng cách hiển thị được lọc bằng trung vị ba mẫu. Phát hiện mép dùng ngay mẫu gốc vượt ngưỡng. Khi bật bảo vệ, bộ điều khiển motor kiểm tra lại tuổi mẫu với giới hạn 250 ms, kể cả khi tác vụ đo đang chờ cảm biến.
- Sau lỗi driver, tác vụ nghỉ 150 ms trước khi thử lại nếu bảo vệ đang bật. Ba lỗi I²C (`-20`) hoặc timeout (`-7`) liên tiếp, kể cả xen kẽ, sẽ khởi tạo lại giao tiếp. Lỗi quang học được lấy mẫu lại theo nhịp bình thường.
- Web di chuyển, joystick, routine, kịch bản và nhịp chuyển động cảm xúc đều
  đi qua interlock động cơ. Ở hướng cảm biến trước, số đo lỗi/mất/cũ chặn tiến
  nhưng vẫn cho phép lùi thoát hiểm. Ở chế độ mặt bàn, số đo lỗi/mất/cũ khóa
  mọi hướng, kể cả lùi; khi đã xác nhận mép, chỉ lùi thẳng bằng cả hai bánh
  được phép. Sau khi số đo lỗi, cờ mép cũ được xóa và vị trí hiện tại chỉ được
  phân loại lại từ mẫu hợp lệ mới; chuyển động vẫn khóa trong thời gian chờ.
  Dừng luôn được chấp nhận.
- Routine **Tự khám phá** giữ bánh chạy liên tục bằng lệnh gia hạn mỗi 100 ms;
  watchdog motor dừng bánh nếu task không gia hạn trong 260 ms. Ở hướng cảm biến
  trước, hành trình tiến được chia thành đoạn ngẫu nhiên 300–800 ms. Sau mỗi
  đoạn, robot chọn ngẫu nhiên một cung rẽ nhẹ, nhún lùi-tiến ngắn, lắc trái-phải
  hoặc nghỉ một nhịp. Các đoạn đổi hướng được kiểm tra qua interlock trước từng
  lần gia hạn motor. Công suất hành trình của tự khám phá là 85% (xung khởi động
  tối đa 90%). Mặt robot thể hiện tò mò khi quan sát, vui vẻ trong nhịp lắc/nhún
  và mở mắt ngạc nhiên ngắn khi gặp vật cản trước lúc bắt đầu lùi.
- Khi phát hiện vật cản phía trước, **Tự khám phá** lùi quãng tương đương 60 mm,
  tiếp tục lùi từng đoạn nếu số đo còn trong ngưỡng, tối đa đến khoảng 150 mm.
  Nếu vẫn chưa thoáng, robot thử tối đa 4 cung lùi ngắn, mỗi cung chọn ngẫu
  nhiên trái hoặc phải. Trong các cung này, tối đa một bánh lùi và bánh kia
  dừng; interlock vì vậy không cấp lệnh tiến khi VL53L0X vẫn báo nguy hiểm.
  Ngay khi mẫu cảm biến xác nhận đã thoáng, robot xoay theo góc mục tiêu đã cấu
  hình rồi tiếp tục khám phá. Nếu hết lượt cung lùi mà vùng trước vẫn nguy hiểm,
  routine dừng để tránh lặp vô hạn. Nếu vật cản lặp trước 2,5 giây di chuyển an
  toàn, góc xoay tăng 20° mỗi lần tới tối đa 300°; sau 10 lần chưa có quãng an
  toàn, routine dừng. Số đo trước không thể kiểm tra vật cản ở hai bên hoặc
  phía sau, nên cần chạy trên mặt phẳng rộng và không giám sát robot gần người,
  vật dễ vỡ hay mép bàn. Thoát vật cản tự động chỉ áp dụng cho routine
  **Tự khám phá**; lệnh tiến từ joystick, API, MCP hoặc routine khác vẫn bị
  interlock từ chối. Người dùng có thể chủ động ra lệnh lùi để thoát.
- Ở chế độ cảm biến hướng xuống mặt bàn, routine vẫn đi từng đoạn tiến ngắn và
  xen kẽ nghỉ ngắn, nhưng không tự quay/lùi ngẫu nhiên khi chưa thấy mép. Cảm
  biến đơn không quan sát được vùng bên/hậu khi robot đổi hướng. Khi đã xác nhận
  mép, quy trình lùi thẳng, xác nhận mặt bàn và xoay đã cấu hình vẫn được giữ.
- Khi một mẫu hợp lệ vượt baseline mặt bàn cộng biên mép, interlock chặn tiến
  ngay. Routine lùi theo quãng tối thiểu/tối đa được cấu hình; mặc định là
  180/300 mm. Sau quãng tối thiểu, nó tiếp tục lùi cho đến khi có số đo mặt bàn
  ổn định trong 700 ms, nhưng tổng quãng lùi không vượt giới hạn tối đa. Sau đó
  robot xoay tại chỗ theo góc mục tiêu mặc định 240° rồi tiếp tục tự khám phá.
  Nếu gặp mép lặp lại, góc tăng 20° mỗi lần, tối đa 300°; hướng xoay luân phiên.
  Bộ đếm chỉ được xóa sau 2,5 giây chạy an toàn liên tục. Sau 8 lần gặp mép mà
  chưa có quãng chạy an toàn, routine dừng để tránh quay vòng vô hạn.
  Nếu không xác nhận được nền ổn định trong giới hạn này, motor dừng và robot
  chờ người dùng đổi hướng. Cảm biến nhìn xuống không giám sát mép bên/hậu trong
  lúc quay, nên chỉ chạy có giám sát trên mặt bàn đủ rộng. Nếu số đo mất/hết hạn
  hoặc giao tiếp I²C lỗi, desk mode khóa cả tiến lẫn lùi; routine chờ mẫu hợp lệ
  tối đa 3 giây rồi thoát nếu
  cảm biến chưa hồi phục. Ba lỗi I²C hoặc timeout liên tiếp khiến firmware khởi tạo lại giao
  tiếp cảm biến trong khi motor bị khóa. Đây là chốt an toàn, không phải giới
  hạn thời gian chạy thông thường. Bấm **Dừng hành vi**, điều khiển joystick hoặc
  nói **“Dừng robot”** để dừng.
- Khi routine, kịch bản chuyển động hoặc cảnh báo an toàn còn hoạt động, chạm đôi
  TTP223 sẽ hủy chuyển động và khôi phục màn OLED; sau đó firmware mở listening
  qua luồng trò chuyện bình thường. Chạm đôi lặp trong lúc lần dừng trước đang
  được xử lý sẽ bị bỏ qua. Interlock vẫn bật và tiếp tục thử đọc lại cảm biến.
- Khi có lệnh lái tay, routine khám phá được hủy trước cả khi thử áp dụng hướng
  lái. Vì vậy nếu interlock chặn hướng tiến/xoay, routine vẫn kết thúc và người
  dùng có thể kéo joystick lùi để thoát. Joystick báo riêng trường hợp bị
  interlock, cảm biến chưa sẵn sàng và lỗi động cơ thay vì báo chung là mất phản
  hồi.
- Routine tự dừng không tự tắt interlock. Nếu cảm biến mặt bàn còn báo mép, chỉ
  lùi thẳng được phép; nếu cảm biến mặt bàn không có số đo hợp lệ, mọi lệnh bánh
  đều bị chặn cho tới khi có số đo mới. Ở chế độ cảm biến trước, lùi vẫn được
  phép để thoát khỏi vùng vật cản.
- Tốc độ bánh đo thực tế, khoảng cách tâm hai bánh và góc xoay mục tiêu có thể
  tinh chỉnh trong webserver, tại **Chuyển động →
  Cảm biến khoảng cách & an toàn → Tinh chỉnh an toàn · Tự khám phá**. Có thể đặt
  tốc độ thực đo ở mức PWM 85% và khoảng cách hai bánh. Tốc độ dùng để ước tính
  cả quãng lùi và góc xoay khi gặp vật cản; góc mục tiêu được dùng sau khi thoát
  vật cản hoặc mép. Quãng lùi tối thiểu/tối đa và thời gian xác nhận mặt bàn chỉ
  áp dụng trong chế độ bảo vệ mép. Dashboard hiển thị thời gian ước tính:
  `lùi_ms = quãng_lùi_mm / tốc_độ_mm_s × 1000`; với kiểu xoay tại chỗ,
  `xoay_ms ≈ góc_rad × khoảng_cách_hai_bánh_mm / (2 × tốc_độ_mm_s) × 1000`.
  Bán kính quỹ đạo mỗi bánh khi pivot xấp xỉ nửa khoảng cách hai bánh. Cấu hình
  được lưu trong NVS và áp dụng cho lần chạy kế tiếp.

| Tùy chọn | Mặc định | Phạm vi |
| --- | ---: | ---: |
| Tốc độ bánh thực đo ở 85% PWM | 80 mm/s | 60–200 mm/s |
| Khoảng cách tâm hai bánh | 100 mm | 60–180 mm |
| Quãng lùi tối thiểu sau khi thấy mép | 180 mm | 80–300 mm |
| Giới hạn lùi tối đa | 300 mm | Từ mức tối thiểu đến 350 mm |
| Mặt bàn phải ổn định trước khi xoay | 700 ms | 300–1.000 ms |
| Góc xoay mục tiêu | 240° | 120–270°; tăng dần tối đa 300° khi gặp nguy hiểm lặp lại |

Khoảng lùi tối đa phải đủ phần quãng bổ sung để xác nhận mặt bàn:
`tối_đa - tối_thiểu ≥ tốc_độ × thời_gian_xác_nhận / 1000`. Dashboard báo trước
nếu cấu hình không thỏa điều kiện này và không cho lưu.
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
  `table_edge`, `calibrated`, `calibration_state`, `range_mm`, `age_ms`, `desk_baseline_mm`, `raw_mm`, `range_status`, `driver_error`, `state`,
  `message`, `obstacle_threshold_mm`, `edge_margin_mm`.
- Nói **“Robot tự khám phá đi”** để gọi `self.robot.be_lively` với
  `mode=explore`. Cảm biến có thể cần tối đa 2,5 giây để lấy mẫu mới sau khi
  vừa bật bảo vệ; trong lúc chờ motor đứng yên. Nếu số đo mất trong lúc chạy,
  routine dừng bánh, chờ cảm biến hồi phục tối đa 3 giây rồi mới tiếp tục; nếu
  không có mẫu hợp lệ, routine thoát. Ở chế độ mặt bàn, robot lùi thẳng sau khi
  mẫu hợp lệ xác nhận mép, chờ đủ thời gian xác nhận mặt bàn an toàn trong giới
  hạn quãng lùi đã cấu hình, rồi quay và tiếp tục. Nếu cảm biến vẫn báo mép hoặc không
  xác nhận được nền ổn định trong giới hạn lùi, robot dừng chờ người dùng đổi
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
chỉ đèn xanh dương đang bật thì cảnh báo dùng đèn đó. Đèn không tự bật để báo
lỗi khi công tắc tổng hoặc cả hai kênh đang tắt.

Trên webserver, mục **Hướng dẫn cảm biến & khẩu lệnh MCP** nằm trong phần thu
gọn và mặc định đóng. Mục này tóm tắt hai hướng lắp, nhịp đo/standby và các
khẩu lệnh chính để người dùng tra nhanh mà không chiếm diện tích dashboard.

Khi bật interlock mà cảm biến chưa có số đo mới, lệnh tiến tiếp tục bị chặn.
Chuyển sang chế độ mép bàn sẽ yêu cầu hiệu chuẩn nếu baseline chưa có; hiệu chuẩn
chỉ bắt đầu khi cảm biến sẵn sàng và chế độ đang chọn là mép bàn.

## API webserver

- `GET /api/distance`: trả cấu hình và trạng thái cảm biến.
- `POST /api/distance`: lưu `enabled`, `mode` (`forward` hoặc `desk`),
  `obstacle_threshold_mm`, `edge_margin_mm`, `explore_speed_mm_s`,
  `edge_retreat_min_mm`, `edge_retreat_max_mm`, `edge_clearance_ms`,
  `wheel_track_mm`, `edge_turn_angle_degrees`.
- Khi chẩn đoán, đối chiếu `raw_mm` với `range_status` và `driver_error`. Giá trị -1 ở mẫu gốc hoặc trạng thái quang học nghĩa là chưa có dữ liệu tương ứng. Theo [bảng mã VL53L0X của ST](https://www.st.com/resource/en/user_manual/dm00279088-world-smallest-time-of-flight-ranging-and-gesture-detection-sensor-application-programming-interface-stmicroelectronics.pdf#page=16), mã 1 chỉ nhiễu, 2 tín hiệu yếu, 3 lỗi cự ly gần, 4 lỗi pha và 5 lỗi phần cứng. Kiểm tra `reading_valid` trước khi dùng số đo.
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

Robot không có encoder ở bánh xe nên tốc độ, quãng lùi và góc xoay là ước tính
theo thời gian. Đo tốc độ thực tế trên mặt phẳng rộng với cùng cấu hình motor/
trim đang dùng, nhập vào dashboard rồi tinh chỉnh dần. Kiểu thoát mép luôn pivot
tại chỗ; không dùng cung lái tiến vì cảm biến không quan sát được mép hai bên.

Firmware đã có cấu hình, cảnh báo OLED/đèn và đường xử lý. Việc xác nhận I²C,
ngưỡng, dừng motor, nội dung cảnh báo và phục hồi hiển thị/đèn vẫn cần thử
trên board có đúng module và cách lắp này.
