# KyNangSo Robot

**KyNangSo Robot**


## Lái robot bằng joystick

Trong **Dashboard → Chuyển động**, giữ và kéo joystick để tiến, lùi,
quay tại chỗ hoặc vào cua khi kéo chéo. Khi vào cua, bánh phía trong dừng,
bánh phía ngoài chạy theo hướng tiến hoặc lùi. Thả tay để dừng. Firmware ngắt motor sau
300 ms nếu không nhận lệnh gia hạn. Dashboard mở một WebSocket khi bắt đầu giữ
joystick và gửi hướng hiện tại mỗi 100 ms, tối đa ba lệnh chưa được xác nhận.
Firmware đóng phiên nếu khoảng cách giữa hai lệnh đạt 300 ms, để dữ liệu đến
muộn không khởi động lại bánh xe. Khi thả tay,
Dashboard gửi vị trí trung tâm rồi đóng kết nối. Nếu mất kết nối, cần nhấn lại
để lái. Cấu hình số bước và thời gian mỗi bước chỉ áp dụng cho lệnh di chuyển
theo bước. Với Hiếu động hoặc Dancing, bấm **Dừng hành vi**.
Khi rảnh, Wi-Fi dùng chế độ tiết kiệm cân bằng. Bấm **Chuẩn bị lái** để mở kết nối
và chuyển Wi-Fi sang hiệu năng trước khi kéo. Trang đóng kết nối khi thả joystick
hoặc nếu chưa kéo sau 5 giây. Robot sau đó trả Wi-Fi về chế độ ứng dụng đang yêu cầu.
Thử lần đầu với bánh nhấc khỏi mặt bàn.


### Cân chỉnh hai bánh

Trong **Cấu hình motor**, chỉnh công suất trái/phải từ 0 đến 100%. Bắt đầu
ở 100% cả hai bên, sau đó giảm bánh chạy nhanh hơn từng 5 điểm phần trăm.
Ví dụ nếu robot lệch trái khi tiến, thử giảm bánh phải từ 100% xuống 95%.
Nếu kênh A nối bánh phải và kênh B nối bánh trái, bật **Kênh A bên phải, kênh B bên trái**.
Đảo chiều và công suất áp dụng cho bánh vật lý sau khi chọn cách đấu.
Mức bù dùng PWM, áp dụng cho các lệnh motor và được lưu qua khởi động lại.
Đây là mức công suất, tốc độ thực vẫn phụ thuộc tải và mặt sàn.

## Mở dashboard từ iPhone

1. Kết nối iPhone và robot vào cùng mạng Wi-Fi. Lần đầu, mở dashboard bằng IP robot đang hiển thị.
2. Trong **Tình trạng hệ thống**, bấm địa chỉ `kynangso-<id>.local` để mở bằng Safari.
3. Trong Safari, chọn **Chia sẻ → Thêm vào MH chính**. Mở lối tắt này sau khi robot khởi động lại hoặc đổi IP.

Robot công bố dịch vụ `_kynangso._tcp` và trả `product`, `device_id`,
`discovery_version` và tên máy đang công bố trong `GET /api/status`.
Nếu mạng khách chặn mDNS, dùng IP hiện trên robot. Nếu mạng cách ly các thiết bị,
chuyển cả hai sang mạng cho phép kết nối nội bộ. Dashboard vẫn dùng HTTP nội bộ.


## Cấu trúc source

Thư mục gốc giữ `kynangso_robot.cc` để khởi tạo phần cứng và nối các module, `config.h`, `config.json` cùng `board_sources.cmake`. Logic được nhóm theo trách nhiệm:

| Thư mục | Trách nhiệm |
| --- | --- |
| `core/` | Controller điều phối và cấu hình dùng chung của robot |
| `features/face/` | Catalog theme, kiểm tra gói SD, lưu lựa chọn và nạp nền |
| `features/motion/` | Điều khiển motor và routine |
| `features/time/` | Báo thức, nhắc việc, countdown, Pomodoro |
| `features/market/` | Hợp đồng dữ liệu bản tin giá có giới hạn cho TFT |
| `features/media/` | Trạng thái phiên phát nhạc |
| `features/live_tv/` | Luồng phát và controller Live TV |
| `features/traffic_camera/` | Phiên snapshot camera giao thông, WSS, tải JPEG và chọn camera trên TFT |
| `features/storage/` | microSD, quản lý file và thư viện offline |
| `features/payment/` | Tạo QR và tài nguyên QR thanh toán |
| `features/firmware/` | OTA KyNangSo qua WSS/HTTPS và báo trạng thái phiên bản |
| `display/tft/` | Mắt robot, layout, spectrum, UI thời gian và font TFT |
| `display/oled/` | Clock/status/chữ chạy và font OLED |
| `integration/` | Đăng ký MCP, web chat và provision WSS qua USB |
| `web/server/` | HTTP handler, kiểm tra request và gọi controller/service |
| `web/ui/` | HTML/CSS/JavaScript nhúng và navigation dùng chung |
| `docs/`, `scripts/`, `tests/`, `partitions/` | Tài liệu, công cụ, kiểm thử và sơ đồ phân vùng |

Luồng gọi: web UI → HTTP handler → controller/service của feature → phần cứng hoặc display. MCP đi qua `integration/` tới cùng controller/service. UI nhúng không chứa logic điều khiển phần cứng.

Khi build, `scripts/pack_web.py` dùng trình biên dịch của board để ghép các
đoạn HTML/CSS/JS trong `web/ui/`, rồi nén gzip từng trang và worker GIF.
Firmware gửi trực tiếp dữ liệu nén từ flash với `Content-Encoding: gzip`.
Trình duyệt tự giải nén. Khi kiểm tra bằng dòng lệnh, dùng
`curl --compressed http://<IP-robot>/`. Khi thêm trang, cập nhật `PAGES`
trong script và dùng `SendPacked` trong handler.

Khi thêm file C/C++, khai báo trong `board_sources.cmake`; CMake chỉ dùng manifest này cho board KyNangSo. Các board khác giữ cách gom source hiện có. Include nội bộ dùng đường dẫn từ gốc board, ví dụ `features/time/robot_time_service.h`, giúp nhận biết module sở hữu và tránh phụ thuộc thứ tự include directory. Test không nằm trong manifest firmware.

Workflow OTA, giới hạn tương thích và kiểm thử trên robot: [docs/features/firmware-ota/README.md](docs/features/firmware-ota/README.md).
Luồng tin tức qua MCP và hiển thị tạm thời trên TFT/OLED: [docs/features/news/README.md](docs/features/news/README.md).
Bản tin thị trường đã crawl qua MCP và hiển thị dạng tile trên TFT: [docs/features/market-data/README.md](docs/features/market-data/README.md).

Board ESP32-S3 cho XiaoZhi với màn hình TFT ST7789, micro và loa I2S simplex, nút bấm, microSD, LED và hai motor DC qua hai cầu H của L298N. OLED SSD1306 phụ, TTP223 và mạch Bluetooth D1 Mini là phần mở rộng tùy chọn, mặc định không khởi tạo hoặc chiếm GPIO. Build chỉ chọn một board factory qua `DECLARE_BOARD(KyNangSoRobot)`.

MCP và web Bluetooth có bảng chọn loa trên TFT: touch chạm đơn chọn tiếp theo (quay vòng), chạm đôi kết nối/quét lại, giữ chạm đóng bảng và dừng motor; BOOT vẫn dùng được nếu có nút, âm lượng chỉnh trên dashboard; OLED phụ (nếu bật) hiển thị tiến trình tạm rồi trở lại nội dung trước. Xem [workflow hiển thị và chọn loa](docs/bluetooth-speaker-wiring.md#quan-sát-và-chọn-loa-trên-robot).

## Phần cứng

Phần mở rộng loa Bluetooth dùng ESP32-WROOM-32 D1 Mini được mô tả trong
[`docs/bluetooth-speaker-wiring.md`](docs/bluetooth-speaker-wiring.md).
Project firmware chính thức cho mạch D1 Mini nằm tại
[`tools/esp32-d1-bluetooth`](../../../tools/esp32-d1-bluetooth/readme.md). Có thể
cấp nguồn/nạp qua USB-C, mở trang local không cần mật khẩu, quét/chọn loa,
chuyển loa đang kết nối và phát âm thử trước khi đấu I2S. D1 Mini vận hành
Bluetooth Classic A2DP riêng; firmware robot ESP32-S3 tiếp tục đảm nhiệm các
module hiện tại. Xem sơ đồ dây và các giới hạn tích hợp trong
[`docs/bluetooth-speaker-wiring.md`](docs/bluetooth-speaker-wiring.md).
Điều khiển Bluetooth tập trung đã được triển khai trong source: webserver và MCP gọi cùng `BluetoothService` trên S3, giao tiếp D1 qua UART; D1 nhận audio I2S từ robot và phát qua A2DP. Build firmware S3 và D1 đã thành công; chưa nạp hoặc kiểm chứng đường UART/I2S trên dây thật. Xem [sơ đồ và trạng thái tích hợp Bluetooth](docs/bluetooth-speaker-wiring.md).

Phần mở rộng OLED, touch và VL53L0X mặc định tắt trong NVS `robot_ext`. Cấu hình build chính thức biên dịch hỗ trợ D1 Bluetooth và VL53L0X để các công tắc tương ứng luôn khả dụng trên web. Bluetooth vẫn tắt runtime theo mặc định; khi tắt, S3 không cài UART2, không chiếm GPIO10/21, không tạo task nhận UART hay timer giao diện Bluetooth và không quảng bá các MCP Bluetooth. VL53L0X cũng tắt runtime mặc định; khi tắt, firmware không tạo task đo, không khởi tạo/khởi động lại bus I²C của cảm biến. Bật hoặc tắt VL53L0X có hiệu lực ngay trên dashboard. OLED áp dụng trực tiếp; touch áp dụng sau reboot. Nếu build biến thể khác với Kconfig tương ứng `n`, công tắc bị khóa và không có hoạt động nền của phần cứng đó. OLED dùng chân đã lưu qua web nếu có.

| Chức năng | GPIO / cấu hình |
| --- | --- |
| Micro I2S WS/SCK/DIN | 4 / 5 / 6; INMP441 L/R nối GND, slot trái |
| Loa I2S DOUT/BCLK/LRCK | 7 / 15 / 16 |
| LED / BOOT / nút âm lượng | Edison: GPIO19 theo sơ đồ, chưa có driver điều khiển firmware; LED tích hợp không dùng (GPIO48 làm SD CS) / 0 / không dùng nút âm lượng vật lý |
| microSD CS/SCK/MOSI/MISO | 48 / 39 / 38 / 40; SPI2 riêng, 10 MHz; VCC 3,3 V, nối GND chung |
| L298N IN1/IN2 (motor A) | 11 / 12 |
| L298N IN3/IN4 (motor B) | 13 / 14 |
| VL53L0X SDA/SCL | 42 / 41; I²C_NUM_0 riêng với OLED; nguồn 3,3 V và GND chung |
| OLED phụ SDA/SCL | Kconfig hoặc cấu hình web; mặc định SDA1 / SCL2, I2C_NUM_1, địa chỉ mặc định 0x3C |
| Nguồn Bluetooth D1 Mini | Rail 3,3 V S3 → pad VCC trên D1 Mini đang dùng, GND chung; xem lưu ý bản board trong tài liệu Bluetooth |
| OLED phụ / TFT | SSD1306 128×32 (tùy chọn, mặc định tắt) / ST7789 240×240 |
| TFT CS/DC/RST/MOSI/SCLK/BL | 46 / 3 / 8 / 18 / 17 / 9 |
| TTP223 I/O / VCC / GND | GPIO tùy chọn qua Kconfig (đề xuất GPIO20) / 3,3 V / GND; chỉ khởi tạo khi bật tính năng |

VL53L0X chỉ hoạt động khi switch **Phần mở rộng tùy chọn → VL53L0X** bật. Nếu phần mở rộng bật nhưng interlock bảo vệ tắt, lấy mẫu khoảng mỗi 3 giây và vào standby giữa các lần đo; khi interlock bật, lấy mẫu khoảng mỗi 120 ms. Tắt switch phần mở rộng sẽ dừng task, đóng driver I²C và ngăn khởi tạo lại cảm biến, giúp tránh tải và log I²C khi không dùng. Dashboard **Chuyển động → Cảm biến khoảng cách & an toàn** chọn một trong hai cách lắp: hướng về trước để chặn lệnh tiến khi có vật cản, hoặc chĩa xuống để chặn chuyển động ra mép sau khi hiệu chuẩn mặt bàn. **Tự khám phá** đi các đoạn ngắn với cung rẽ, nhún lùi-tiến và lắc ngẫu nhiên; khi cảm biến trước gặp vật cản, robot lùi rồi thử cung lùi trái/phải trước khi xoay lúc vùng trước đã thoáng. Khuôn mặt đổi theo trạng thái tò mò, vui vẻ và ngạc nhiên. Lệnh tiến tay vẫn bị interlock chặn. Hướng dẫn cấu hình, hành vi API/MCP và giới hạn của một cảm biến: [VL53L0X và điều hướng an toàn](docs/features/distance-safety/README.md).

> Module microSD mini mới nối CS48, MOSI38, CLK39, MISO40, VCC3,3 V và GND chung. GPIO48 được dành cho SD CS nên LED tích hợp không dùng; firmware cũng không dùng các nút âm lượng vật lý, có thể chỉnh âm lượng qua dashboard. Không dùng GPIO35–37 cho SD vì cấu hình hiện tại bật Octal PSRAM và các chân này dành cho bộ nhớ. Module microSD đời trước dùng map MISO39 và từng được thử với VCC5 V; không áp dụng pin map hoặc mức nguồn của module cũ cho module mini mới.

Sơ đồ đấu dây hiện tại: [`PNG`](docs/circuit_diagram.png), [`SVG`](docs/circuit_diagram.svg), cập nhật ngày 15/11/2026 (OLED SDA1/SCL2, nguồn D1 lấy rail 3,3 V, LED Edison GPIO19). Trên D1 Mini đang lắp, nối rail này vào pad VCC; không áp dụng nhãn pad này mặc định cho mọi bản clone. Xem [ghi chú nguồn và pin map Bluetooth](docs/bluetooth-speaker-wiring.md). Bản trực tuyến tham khảo tại https://app.cirkitdesigner.com/project/68109f8c-2d1c-428a-bdca-f183fb424fa7. Sơ đồ trong repo là tham chiếu đấu dây hiện tại và có minh họa OLED SSD1306; OLED là ngoại vi tùy chọn, firmware không khởi tạo hay chiếm GPIO khi chưa bật và gán chân. Mặc định firmware gán motor A ở bên trái, motor B ở bên phải; sơ đồ mạch chỉ cho biết cặp dây, không xác nhận vị trí thực tế trên thân robot. Motor B đảo chiều theo mặc định để hai bánh cùng tiến khi bấm Forward. Nếu đấu A bên phải, bật tùy chọn đổi bên A/B rồi hiệu chỉnh hai ô đảo chiều. Không đổi GPIO của board hiện có chỉ để hỗ trợ phần cứng khác; board identity ảnh hưởng OTA.

Phần hướng dẫn chạm dưới đây chỉ áp dụng khi đã bật TTP223 và gán GPIO trong Kconfig.
TTP223 dùng ngõ ra trực tiếp (chạm thì LED sáng, thả thì tắt). Khi bảng Bluetooth đang hiển thị, chạm đơn chọn loa tiếp theo theo vòng, chạm đôi kết nối loa đang chọn hoặc quét lại khi danh sách trống; giữ chạm đóng bảng đồng thời dừng motor. Các thao tác bên dưới áp dụng ngoài bảng Bluetooth. Chạm đơn khi robot rảnh chuyển qua vòng 21 biểu cảm và phát âm báo tương ứng. Biểu cảm idle được lưu trong NVS; ô Đang nói chỉ hiện thử trong 5 giây rồi trả lại mặt idle. Không chạy bánh xe. Khi phát playlist online hoặc danh sách album/ca sĩ từ SD, chạm đơn chuyển sang bài kế. Chạm đơn khi phát một bài riêng hoặc radio không đổi bài. Chạm đôi khi rảnh bắt đầu hội thoại như nút BOOT; chạm đôi lần nữa khi đang nghe sẽ gửi lệnh dừng nghe và kết thúc phiên về trạng thái chờ. Chạm đôi khi robot đang nói sẽ ngắt lời và chuyển sang nghe thủ công. Khi đang phát nhạc online/SD hoặc radio, chạm đôi dừng player tương ứng và đưa robot về `idle`. Chạm đôi ở các trạng thái khác không làm gì. Nhấn giữ 1,2 giây dừng motor ngay, kể cả routine hoặc nhịp chuyển động cảm xúc; không dừng nhạc hay đổi bài. Thư viện nút bấm lọc nhiễu và chờ 350 ms để phân biệt chạm đơn/chạm đôi. Khi robot khởi động, chạm đơn/đôi không điều khiển player hay thay đổi màn hình. Việc dừng motor vẫn có hiệu lực ở mọi trạng thái.

#### Giả lập thao tác chạm

Trên Dashboard, mở **Chẩn đoán → Giả lập cảm biến chạm** và chọn **Chạm**,
**Chạm đôi** hoặc **Giữ chạm**. Robot xử lý như khi dùng TTP223, kể cả khi chưa
gắn hoặc chưa bật cảm biến trong phần mở rộng.

#### Âm báo chạm tùy chọn

Mở **Dashboard → Âm thanh → Âm báo theo biểu cảm**.

1. Chọn nhiều file MP3 (tối đa 1 MiB mỗi file). Dùng tên biểu cảm như
   `Vui.mp3`, `happy.mp3` hoặc `Ngạc nhiên.mp3` để web tự gán.
2. Nghe thử từng file ngay trong bảng của trình duyệt. Chọn lại biểu cảm
   cho tên chưa nhận diện. Nếu hai file cùng một ô, đổi mapping hoặc bỏ bớt
   file trước khi lưu. Nghe thử không tải file lên robot.
3. Bấm **Lưu âm báo vào thẻ**. Web tạo thư mục `/robot/sounds/touch/`
   và lưu từng file theo tên chuẩn, ví dụ `happy.mp3`. Ô đã có file sẽ
   được thay sau khi file mới tải xong. Nếu cả lô bị gián đoạn, các file đã báo
   lưu thành công vẫn ở trên thẻ.

Có thể cài từng file riêng. Robot dùng âm báo tích hợp khi thiếu thẻ hoặc
không mở được file tương ứng. Ô Đang nói dùng để thử phản hồi chạm, không
phát thêm âm báo trong lúc trợ lý đang nói.

Khi phát âm báo chạm, TFT tiếp tục hiện biểu cảm mà không mở visualizer.


GPIO19 là USB D−, được dành cho nhánh LED Edison theo sơ đồ mới; GPIO20 là USB D+ của ESP32-S3. Touch mặc định tắt trong NVS, nên không chiếm GPIO20. Biến thể KyNangSo hiện tắt USB Serial/JTAG và console USB phụ trong `config.json`, dùng USB-UART; thiết lập console này độc lập với touch. Nếu chuyển biến thể sang native USB, phải giải phóng cả GPIO19 khỏi nhánh LED và GPIO20 khỏi TTP223.

OLED dùng I²C 100 kHz và kiểm tra ACK tại địa chỉ đã cấu hình trước khi tạo driver SSD1306. Nếu probe timeout, thử phục hồi bus đúng một lần rồi probe lại (mỗi probe tối đa 40 ms); log kèm mức SDA/SCL để phân biệt bus bị giữ. `GET /api/oled_config` trả thêm `enabled` (đang áp dụng), `available` (khởi tạo thành công), `last_error` (lỗi gần nhất). Công tắc OLED trong phần mở rộng áp dụng ngay qua application task; khi tắt sẽ giải phóng panel/bus và cho task hiển thị ngủ. Nếu màn hình không trả lời, không tạo task render mới hoặc tự thử liên tục; sửa nguồn/dây/địa chỉ rồi bấm **Khởi tạo lại**. Thông báo “đã lưu”/“đã yêu cầu” chỉ xác nhận tiếp nhận lệnh, trạng thái kết nối mới xác nhận driver đã khởi tạo. Lỗi `ESP_ERR_TIMEOUT`/I²C transaction timeout cần kiểm tra rail nguồn, GND, SDA/SCL và pull-up; địa chỉ cấu hình phải là địa chỉ 7-bit (thường `3C` hoặc `3D`). Không tự đổi chân hay quét GPIO khác khi lỗi. Sau khi nạp bản mới, NVS vẫn giữ chân OLED đã lưu: vào **Màn hình → Thông số phần cứng OLED → Dùng chân theo sơ đồ → Lưu cài đặt** để chuyển SDA1/SCL2, rồi kiểm tra `available=true`. Mặc định Kconfig/board và form web đều là SDA1/SCL2; không tự ghi đè cấu hình dây tùy chỉnh. API hiện có nhận `POST /api/oled_config` với `sda:1`, `scl:2` cùng các trường cấu hình OLED còn lại.

## Điều khiển và web API

Khi Wi-Fi kết nối, địa chỉ IP hiện trên TFT và HTTP server chạy cổng 80. Trang `/` là dashboard responsive gồm bốn hướng Forward/Backward/Left/Right, Stop, lựa chọn đảo chiều từng motor, chat qua hàng đợi MCP, cấu hình TFT và nhóm điều khiển OLED. LED Control được cố ý loại khỏi UI theo yêu cầu. Forward/Backward chạy hai motor cùng chiều logic; Left/Right quay tại chỗ bằng hai motor ngược chiều logic. Hai chân EN của L298N phải được enable/jumper. Lái thường dùng mức bật/tắt; PWM tần số cao chỉ được khởi tạo khi cần bù tốc độ hoặc chạy Tự khám phá chậm. Hết thời gian lệnh, timer tự đưa cả bốn chân IN về mức thấp; Stop cũng tắt ngay.

Tên trường `steps` được giữ để tương thích API cũ nhưng **không phải số bước motor**. Thời gian chạy xấp xỉ `abs(steps) × delay_ms` mili-giây; `delay_ms` là mili-giây mỗi đơn vị, không phải tốc độ quay. Giới hạn `steps` là 1..30000 với lệnh mới, `delay_ms` là 1..100; mỗi lệnh bị giới hạn tối đa 10 giây để an toàn. Trước khi thử trên sàn, nâng robot khỏi mặt đất và dùng thời gian ngắn (ví dụ 200 đơn vị × 1 ms).

- `POST /api/move`: `{ "direction": "forward", "steps": 200, "delay_ms": 1 }`; direction là `forward`, `backward`, `left` hoặc `right`. API cũ `{ "steps": -200 }` vẫn chạy lùi, giá trị dương chạy tiến.
- `POST /api/stop`: dừng cả hai motor.
- `GET/POST /api/config`: cấu hình `steps`, `delay_ms`, `left_inverted`, `right_inverted`; lưu NVS namespace `motor_config`. Các client cũ không gửi hai cờ đảo chiều sẽ giữ giá trị đã lưu.
- `GET/POST /api/oled_config`: địa chỉ, SDA/SCL, width/height, `rotation` (0 hoặc 180 độ), `mode` (`0=clock`, `1=marquee`, `2=status`, `3=off`), `text`, `speed` (1–5), `font_size`, `contrast` và `invert`; lưu NVS và khởi tạo lại OLED sau khi lưu. Mode marquee bắt đầu với chữ nhìn thấy ngay và task render được đánh thức sau khi áp dụng cấu hình. `POST /api/oled_message` đổi sang mode chữ chạy và cập nhật nội dung mà không reset I2C; `POST /api/oled_clear` tắt nội dung; `POST /api/oled_test` khởi tạo lại OLED.
- OLED chữ chạy dùng Noto Sans 1-bit ở cỡ 10 px (Nhỏ) và 14 px (Lớn); “Tự động” chọn 14 px nếu chuỗi vừa chiều ngang, nếu dài sẽ dùng 10 px. Font 14 px đã có trên TFT được tái sử dụng; chỉ bổ sung font 10 px cho OLED. Đồng hồ và trạng thái nhỏ trên màn hình chính vẫn dùng bitmap 5×7; thông tin cảm biến và Bluetooth dùng Noto Sans 10 px để hiển thị dấu tiếng Việt nhất quán. Emoji ngoài bộ Noto tiếp tục dùng bitmap OLED.
- `GET /api/status`: trạng thái Wi-Fi, IP, trạng thái hội thoại và free heap để dashboard cập nhật.
- `GET/POST /api/volume`: đọc mức loa hiện tại hoặc gửi `{ "volume": 0..100 }`; cập nhật codec qua `Application::Schedule()`. Dashboard có thanh âm lượng và nút ±10; nút âm lượng vật lý không dùng, GPIO38 dành cho SD MOSI.
- `GET /storage`: trang quản lý microSD; có liên kết từ dashboard chính. Dùng thẻ FAT32 để bring-up. Không có thẻ hoặc lỗi nguồn/dây sẽ báo lỗi trong trang này và log `RobotSD`, không làm firmware dừng boot. Firmware không tự format hay tự lặp mount liên tục.
- Ảnh dùng root cố định `/robot/images/`; tạo album bằng thư mục con, ví dụ `/robot/images/Gia-dinh/` hoặc `/robot/images/Du-lich/`. Khi tải ảnh qua trang `/storage`, trình duyệt nhận ảnh đầu vào tối đa 5 MiB, áp dụng chiều EXIF, thu vừa cạnh dài 480 px và nén thành JPEG tối đa 512 KiB trước khi upload; ảnh trong suốt được ghép nền trắng. Tên file đầu ra đổi sang `.jpg`; file trùng tên sẽ bị từ chối. Chuyển đổi chạy trên máy mở trình duyệt, không dùng RAM robot. Chép file trực tiếp vào thẻ sẽ bỏ qua bước này. Trong `/storage`, file `.jpg`/`.jpeg` có nút `Xem TFT`; thư mục con trực tiếp của `/robot/images/` có nút `Trình chiếu album` chọn thứ tự tuần tự (theo tên đường dẫn, không lặp) hoặc ngẫu nhiên (xáo trộn, không lặp), đặt thời gian 5–60 giây mỗi ảnh (mặc định 15 giây), xem hết ảnh đã index rồi tự về mặt robot và nút `Dừng trình chiếu album`. Qua chat, MCP `sd_photo_search` tìm theo tên file/album, `sd_photo_show` hiện ảnh cụ thể tối đa 120 giây, `sd_album_random` chiếu ngẫu nhiên tối đa 50 ảnh và `sd_album_stop` dừng/đóng ảnh. Index đường dẫn gọn được dựng lười khi tìm lần đầu, cấp phát khoảng 52 KiB trên PSRAM cho 256 ảnh và tự làm mới sau upload/xóa/tạo thư mục hoặc mount lại; không cache bitmap, không ghi catalog lên thẻ. Nếu vượt giới hạn, kết quả báo `truncated`. JPEG lưu trên thẻ giới hạn 512 KiB và 512 × 512 pixel. Màn hình ảnh được ưu tiên sau boot và audio visualizer, còn QR vẫn ở trên cùng.
- `GET /api/storage?op=status`: trạng thái `mounting/mounted/unmounted/error`, tổng dung lượng, chỗ trống đã đo và upload đang dở. `space_valid=false` sau thao tác ghi/xóa; bấm **Cập nhật dung lượng** để đo lại ở worker.
- `GET /api/storage?op=list&path=/&offset=0`: tối đa 24 mục/trang, trả `more` và `next_offset`; tên UTF-8, đường dẫn tối đa 192 byte, mỗi thành phần tối đa 120 byte. Đường dẫn bắt đầu từ gốc thẻ, không nhận `..`, file ẩn, tên kết thúc bằng dấu chấm/khoảng trắng hoặc tên dành cho upload tạm.
- `POST /api/storage?op=mount|unmount|refresh`: xếp yêu cầu vào worker SD; response là đã nhận lệnh, cần đọc `status` để biết hoàn tất. Chỉ tháo thẻ khi trạng thái là `unmounted`; không có chân card-detect nên chưa hỗ trợ tự nhận biết cắm/rút thẻ.
- `POST /api/storage?op=mkdir|delete|abort_upload&path=<đường dẫn URL-encoded>`: tạo thư mục, xóa file/thư mục cùng toàn bộ nội dung bên trong hoặc hủy file upload tạm. UI yêu cầu xác nhận khi xóa thư mục.
- `POST /api/storage/upload?path=<đường dẫn URL-encoded>&offset=0&total=<số byte>`: body nhị phân tối đa 1 MiB/khối, file tối đa 1 GiB. Giao diện lấy kích thước khối từ API trạng thái; firmware nhận buffer 1 MiB trong PSRAM và báo lỗi rõ ràng nếu không cấp phát được. Firmware chỉ `fsync` trước khi chốt file hoàn chỉnh. Gửi khối tuần tự với offset chính xác. Ghi file tạm `.robot-upload`, đóng/sync rồi đổi tên sau khối cuối; từ chối file đích đã tồn tại. Không ghi đè âm thầm. Khi upload bị ngắt, dùng **Hủy upload dang dở** hoặc **Tháo thẻ an toàn**; sau mất điện, tải lại cùng đường dẫn từ offset 0 để thay file tạm còn sót.
- `POST /api/storage?op=delete&path=<đường dẫn URL-encoded>`: xóa file hoặc xóa đệ quy thư mục cùng mọi file/thư mục bên trong. Giao diện hiện hộp xác nhận riêng cho xóa thư mục và nêu rõ thao tác không thể hoàn tác; không cho xóa gốc thẻ. Giới hạn độ sâu thư mục lồng là 16 cấp.
- `POST /api/storage?op=play&path=<đường dẫn URL-encoded>`: phát file MP3 (`.mp3`) và Ogg/Opus (`.ogg`, `.opus`) trực tiếp từ microSD. `/storage` hiện nút Phát cho ba đuôi này; `POST /api/storage?op=stop` dừng playback. `SdAudioInput` chỉ đọc file có giới hạn, còn `NotifyPlayer` và `AudioStreamDecoder` dùng chung cho SD/HTTP. Decoder được chọn một lần từ nội dung đầu stream, nên đổi tên file không chuyển đổi định dạng. MP3 dùng parser/decoder streaming của Espressif, trộn stereo về mono và resample theo output của board; PCM đi qua cùng hàng đợi loa, visualizer và tiến độ subtitle. Trong lúc file đang phát, xóa/ghi/tải file hoặc tháo thẻ bị từ chối để bảo vệ luồng đọc; sau khi dừng có thể thao tác lại. Không cần mạng để tải audio từ thẻ.
- `GET /api/storage/download?path=<đường dẫn URL-encoded>`: tải file tối đa 1 GiB dạng attachment, đọc từng khối 4096 byte. Tác vụ file HTTP chạy bằng async request ở worker riêng, tối đa một tác vụ tại một thời điểm; motor Stop và các API điều khiển vẫn được HTTP task phục vụ. Tài nguyên I/O thẻ được tuần tự hóa với mount/unmount.

MicroSD hỗ trợ quản lý file, phát offline MP3/Ogg Opus, tìm và phát playlist theo album/ca sĩ, chuyển bài trong playlist, xem JPEG/album trên TFT, chuông lịch tùy chọn và nhật ký chẩn đoán offline bật chủ động. Playlist hiện giới hạn trong album/ca sĩ; chưa có hàng đợi tùy ý hoặc WAV. `CONFIG_ENABLE_MP3_PLAYBACK` bật mặc định cho KyNangSo Robot; board khác có thể bật nếu đủ flash/RAM. Decoder và resampler MP3 chỉ tồn tại trong phiên phát; scratch PCM cố định tối đa 4.608 byte, hàng đợi loa vẫn có giới hạn. Các thư mục chính gồm `/robot/music`, `/robot/sounds`, `/robot/images`, `/robot/profiles`, `/robot/logs` và `/robot/ir`; âm báo lịch nằm trong `/robot/sounds/ringtones`. Nhật ký offline mặc định tắt và không gửi dữ liệu qua mạng. NVS vẫn lưu trong flash. Module microSD đời trước đã được thử với VCC 5 V; module microSD mini mới dùng VCC 3,3 V theo thông tin phần cứng. Không suy rộng mức nguồn giữa hai module; xem ghi chú pin map ở trên.
- `GET/POST /api/tft_config`: `{ "rotation": 0|90|180|270 }`. Do màn hình lắp xoay phải 90° và mapping phần cứng ST7789 của `esp_lvgl_port`, dùng 90° để bù và hiển thị đúng chiều. Lưu NVS và vẽ lại toàn màn hình qua LVGL, giữ sau khi khởi động lại.
- `GET/POST /api/qr_config`: `{ "payload": "nội dung QR gốc", "caption": "chú thích" }`. Payload tối đa 256 byte UTF-8, caption 96 byte, không nhận ký tự điều khiển. Lưu một QR mặc định trong NVS; payload rỗng chọn lại bitmap ngân hàng ban đầu. GET trả thêm `valid` và `source`; không cache response vì có thể chứa dữ liệu tài khoản.
- `POST /api/qr/show`: `{ "type": "payment|custom|ip", "duration_ms": 30000 }`; `custom` nhận thêm `payload` và `caption`, chỉ hiện tạm, không lưu. `ip` tạo URL `http://<IP hiện tại>/`; `payment` chỉ dùng QR chủ robot đã lưu hoặc bitmap ban đầu. Thời lượng 5–120 giây, mặc định 30; response `scheduled` không phải xác nhận màn hình đã vẽ xong.
- `POST /api/prompt`: `{ "prompt": "..." }` (tối đa 1000 byte UTF-8) trả HTTP 202 và `request_id` khi bắt đầu phiên. HTTP 409 phân biệt `prompt_pending`, `conversation_active` và `robot_busy`, kèm thông báo tiếng Việt và state thiết bị. Firmware gửi trigger ngắn `web_chat` qua `listen/detect`; câu lệnh đầy đủ được chuyển khi AI gọi tool không đối số `self.web_chat.consume_pending`. Tool này chỉ lấy prompt đang chờ, không dùng để cấu hình wake word hay ngôn ngữ.
- `GET /api/prompt_status?request_id=<id>` theo dõi riêng một lần gửi với các trạng thái `queued`, `trigger_sent`, `consumed`, `responding`, `completed`, `failed`, `timeout` hoặc `superseded`. `trigger_sent` chỉ xác nhận đã gửi trigger; `consumed` xác nhận MCP đã lấy nội dung; `completed` xác nhận robot đã dừng lượt TTS sau khi MCP nhận prompt. Tùy thứ tự sự kiện từ server, TTS có thể bắt đầu trước lệnh MCP; prompt vẫn được giữ và MCP được phép lấy trong trạng thái `responding`. Nếu robot phát phản hồi mà MCP chưa nhận prompt, dashboard báo lỗi và giữ nguyên nội dung để gửi lại. Nếu MCP chưa lấy tin trong 30 giây, nội dung hết hạn. Nếu phản hồi chưa bắt đầu trong 30 giây sau khi MCP nhận tin, hoặc lượt nói không kết thúc trong 120 giây, firmware đóng phiên và báo timeout. Dashboard theo dõi theo `request_id` đến hết hai khoảng chờ và nhận nội dung từng câu qua trường `reply` sau khi MCP lấy tin.
- Trong toàn bộ phiên chat web, firmware tạm dừng thu micro và wake word để tránh âm thanh nền làm ngắt hoặc chen vào câu trả lời. Sau khi phiên hoàn tất hoặc đóng, robot trở về idle và khôi phục wake word theo cài đặt hiện hành. Chat web mặc định ưu tiên tiếng Việt và vẫn làm theo ngôn ngữ được yêu cầu trong prompt; wake word chỉ ảnh hưởng tương tác qua micro.

Trong **Dashboard**, chọn biểu tượng chat ở góc dưới bên phải. Nhấn Enter để gửi hoặc Shift + Enter để xuống dòng. Đóng cửa sổ chat vẫn giữ tối đa 60 bong bóng trong tab cho đến khi tải lại. Robot chỉ giữ phản hồi gần nhất trong RAM (khoảng 4 KiB), trả về theo mã lượt gửi và không lưu hội thoại vào thẻ. Nếu gửi lỗi, ô nhập khôi phục tin cũ khi chưa có bản nháp mới.

Firmware chỉ kích hoạt model có trong
phân vùng assets. Có thể cài một model WakeNet khác từ **MyRobot → Thư viện →
Từ đánh thức** qua USB; trang kiểm tra checksum và chỉ ghi phân vùng assets tại
`0x800000`, giữ nguyên firmware, hai slot OTA và NVS. Mỗi lần chỉ lưu một model
WakeNet trong assets để giới hạn dung lượng flash và tránh mở nhiều detector.
Xem [hướng dẫn cấu hình giọng nói](docs/features/voice-settings/README.md).

OLED dùng renderer bitmap cục bộ với các mode `clock`, chữ chạy, `status` và `off`; trước khi đồng bộ giờ, đồng hồ hiển thị `--:--:--`. Mode `status` được bố trí hai nửa trên OLED 128×32: đồng hồ `HH:MM:SS` ở dòng trên bên trái, ngày `dd/mm/yy` ở dòng dưới bên trái, cột sóng Wi-Fi ở phía trên bên phải và `IDLE`/`LISTENING`/`SPEAKING` bên dưới. Font 5×7 được giữ cho chữ Latin/số/dấu câu; các dấu tiếng Việt phổ biến được vẽ bổ sung phía trên hoặc dưới glyph. Firmware cũng có một bộ emoji đơn sắc nhỏ (ví dụ 😀 😢 😡 🤖 👍 👎 ❤ ⚠ ✅ ⭐). Unicode ngoài bộ glyph sẽ hiện `?`, emoji phức hợp/đa màu không được hỗ trợ như trên màn hình điện thoại. Tùy chọn xoay OLED 180 độ áp dụng khi vẽ pixel, còn TFT xoay qua LVGL/panel. Motor còn có MCP user-only tools `move_motor`, `stop_motor`, `set_motor_speed`; `move_motor` dùng `steps` có dấu để tiến/lùi và `set_motor_speed` giữ tên API cũ nhưng thực chất chỉnh mili-giây mỗi đơn vị.

HTTP chưa có TLS/xác thực. Chỉ dùng trong mạng tin cậy, không forward cổng 80 ra Internet. Body JSON tối đa 8192 byte; riêng media giới hạn 48 dòng lyric, mỗi dòng tối đa 96 byte UTF-8. Cấu hình NVS vẫn được kiểm tra trước khi ghi.

Trang **Nhịp sống** tại `/time` (liên kết từ dashboard) quản lý báo thức, nhắc
việc, countdown và Pomodoro. `GET /api/time` trả giờ hiện tại, lịch, phiên đếm
và trạng thái NVS; `POST /api/time` nhận các lệnh sau, trả `ok/error` để xác nhận:

- `add`, `kind=alarm`: `hour`, `minute`, `title`, `days` là bitmask Chủ nhật
  bit 0 đến thứ bảy bit 6; 0 báo một lần kế tiếp, 127 mỗi ngày, 62 ngày làm việc.
- `add`, `kind=reminder`: `at=YYYY-MM-DDTHH:MM`, `title`; dùng giờ Việt Nam
  UTC+7, không phụ thuộc múi giờ máy mở trình duyệt. `days` mặc định 0 để nhắc
  một lần; chọn bit ngày để lặp hàng tuần. `at` là mốc bắt đầu, lịch chạy vào
  ngày được chọn đầu tiên từ mốc đó trở đi. Ngày sai/đã qua bị từ chối.
- `status`/`list` trả toàn bộ lịch, `today` lọc lịch bật đến hạn trong ngày,
  `next` trả lịch bật kế tiếp. Kết quả được sắp theo giờ và có `due_local` theo
  giờ Việt Nam để MCP trả lời trực tiếp.
- `rename` đổi tên; `reschedule` đổi giờ báo thức hoặc thời điểm nhắc việc và
  giữ nguyên quy tắc lặp; `repeat` đổi ngày lặp (`days` trong HTTP, `repeat_days`
  trong MCP); `skip` bỏ lần tới của lịch lặp
  nhưng giữ các lần sau. Các thao tác sửa/xóa/bỏ qua dùng `id` lấy từ danh sách.
  `enable`/`disable` bật/tắt, `delete` xóa; `dismiss` xác nhận thông báo,
  `snooze` tạo nhắc lại nếu còn chỗ trong 8 lịch. Dashboard có mốc 5, 10 và 15 phút; API mặc định 5 phút và nhận `minutes` từ 1 đến 60. Lịch đã hoàn tất
  vẫn được giữ để xem/xóa. Trang `/time` cũng cho chọn ngày lặp khi tạo nhắc
  việc và có nút bỏ lần tới cho lịch lặp đang bật.
- `countdown`: `seconds` 1–86400 và `title`. `pomodoro`: `focus_minutes` 1–180,
  `break_minutes` 1–60, `long_break_minutes` 1–120, `rounds` 1–12. Mặc định
  25/5/15 phút, 4 vòng; nghỉ dài ở vòng cuối rồi kết thúc. Một phiên tại một thời điểm.
- `pause`, `resume`, `stop` điều khiển phiên; `hide`/`show` ẩn/hiện TFT nhưng
  không dừng đồng hồ. Thông báo đến hạn vẫn hiện kể cả khi đã ẩn phiên.

Luồng xử lý: HTTP hoặc MCP `self.time.schedule` / `self.time.timer` gọi chung
`RobotController::TimeService()`. `RobotTimeService` có worker ưu tiên thấp,
kiểm tra mỗi giây, lưu tối đa 8 lịch trong namespace NVS `robot_time`, khóa
`entries_v1`. Worker chỉ gửi tối đa một cập nhật UI đang chờ qua
`Application::Schedule()`; `RobotTimeView` vẽ bằng LVGL dưới display lock.
Không cần SD hay service MCP mới để chạy lịch đã lưu. Ví dụ nói: “Báo thức
7 giờ mỗi ngày”, “Nhắc tôi uống thuốc lúc 8 giờ thứ hai, tư, sáu”, “Hôm nay có
lịch gì?”, “Lịch nào sắp tới?”, “Đổi báo thức đi làm thành 7 giờ 15”, “Bỏ qua
lần báo thức tới”, “Đếm ngược 5 phút”, “Bắt đầu Pomodoro 25 phút”. Khi sửa hoặc
xóa, MCP phải đọc danh sách trước, xác định đúng lịch theo tên; nếu tên trùng
thì hỏi lại. AI cần gọi tool và đọc `ok=true`; lời chatbot riêng lẻ không xác
nhận thao tác đã hoàn thành.

### Kịp giờ

Trên `/time`, mở **Kịp giờ**, nhập giờ cần có mặt theo giờ Việt Nam và số
phút chuẩn bị, di chuyển, dự phòng. Bấm **Xem trước** để đọc ba mốc trên web
và TFT. Ví dụ có mặt 08:00, chuẩn bị 15 phút, đi đường 25 phút và dự phòng
10 phút thì robot đề xuất **07:10 chuẩn bị → 07:25 xuất phát → 08:00 có mặt**.

Bấm **Lưu kế hoạch** để lưu các mốc còn ở tương lai. Robot giữ một kế hoạch
Kịp giờ và dùng tối đa ba ô trong tám ô lịch. Để dời lịch, sửa giờ cần có mặt,
xem trước rồi lưu lại. Các mốc cũ được thay cùng lúc. Nút **Đã chuẩn bị** và
**Đã xuất phát** xác nhận từng mốc; **Hủy kế hoạch** bỏ toàn bộ nhóm.

Qua hội thoại, hãy nói “Tôi cần có mặt lúc 8 giờ sáng thứ Hai, chuẩn bị 15
phút, đi 25 phút, dự phòng 10 phút.” MCP `self.time.arrival_plan` tính và
hiện trước, rồi chờ bạn xác nhận trước khi lưu.

### Hôm nay của tôi

Mở `/time` và bấm **Xem tóm tắt trên robot**, hoặc hỏi robot “Hôm nay có
gì cần chú ý?”. MCP `self.time.daily_briefing` trả danh sách lịch còn lại của
ngày theo giờ Việt Nam, thời tiết quan sát gần đây và, khi còn đủ thời gian,
mốc chuẩn bị 15 phút trước lịch kế tiếp. Nói “Nhắc tôi trước lịch đó 15 phút”
để tạo nhắc việc theo mốc gợi ý. Robot chỉ lưu nhắc việc khi bạn yêu cầu.

TFT lần lượt hiện lịch, thời tiết và gợi ý chuẩn bị nếu có; mỗi thẻ hiện
khoảng 7 giây. Bản tóm tắt nhường màn hình cho hội thoại, báo thức và media.
Nếu chưa có thời tiết gần đây, robot yêu cầu làm mới qua Device Bridge
khi online. Kết quả trả ngay phản ánh dữ liệu đã có tại lúc bấm.

#### ✅ Kiểm tra để nghiệm thu

1. Trong `/time`, tạo một lịch cá nhân còn lại trong hôm nay, cách hiện tại ít
   nhất 20 phút; nếu muốn kiểm tra thẻ chuẩn bị, đặt mốc chuẩn bị trước lịch 15
   phút. Dùng lịch thử rồi xóa sau khi xong.
2. Đảm bảo thời tiết đã được cập nhật gần đây, rồi bấm **Xem tóm tắt trên robot**.
   TFT phải hiện đúng lịch hôm nay, thời tiết và mốc chuẩn bị khi đủ điều kiện;
   các thẻ chuyển sau khoảng 7 giây và giao diện trở lại bình thường.
3. Hỏi **“Hôm nay có gì cần chú ý?”** và đối chiếu lại tên/giờ. Kết quả không
   được đưa lịch nghe Radio, xem TV hoặc xổ số vào danh sách cá nhân.

✅ Hoàn tất khi cả nút web và câu thoại hiển thị dữ liệu đúng trên TFT, không
lẫn lịch dịch vụ, không mắc kẹt ở màn tóm tắt và thời tiết phản ánh dữ liệu mới
nhất robot đang có. Nếu không có lịch hoặc thời tiết, robot phải thể hiện đúng
trạng thái thiếu dữ liệu thay vì dựng thông tin.

### Hẹn giờ nhanh

Trên `/time`, chọn **3 phút**, **5 phút** hoặc **10 phút** để đếm ngược ngay.
**Tập trung 25 phút** chạy một vòng Pomodoro trên TFT. Kết thúc phiên hiện tại
trước khi bắt đầu phiên mới.

### 🌙 Ngày âm lịch Việt Nam trên `/time`

Mở **Đổi ngày âm để đặt nhắc việc**, chọn ngày trên lịch rồi bấm đổi. Robot tự xét tháng thường và tháng nhuận.
Nếu có hai kết quả hợp lệ, chọn ngày dương muốn dùng. Bấm **Dùng cho nhắc việc** để điền ngày
dương vào form. Form giữ giờ đã nhập hoặc gợi ý 09:00. Kiểm tra giờ rồi bấm
**Tạo nhắc việc**. Phép đổi chạy trên robot và chỉ điền một ngày cụ thể.


Thẻ đồng hồ hiển thị thêm ngày âm hiện tại sau khi robot đồng bộ giờ. Firmware
tự tính lịch Việt Nam theo múi giờ `UTC+7`, không gọi MCP/server và không cần
microSD. API `GET /api/time` trả object `lunar` gồm `available`, `day`, `month`,
`year`, `leap_month` và `label`; trường này chưa khả dụng nếu giờ chưa đồng bộ
hoặc ngày nằm ngoài phạm vi năm 1900–2100.

> Lịch tháng bắt đầu theo ngày sóc tại giờ dân sự Việt Nam. Firmware dùng thuật
> toán chuyển đổi [Hồ Ngọc Đức](https://www.xemamlich.uhm.vn/calrules.html), dựa
> trên các phép tính thiên văn Meeus. Đây là ngày âm dân sự UTC+7, không phải dữ
> liệu lịch sử hiệu chỉnh theo múi giờ từng thời
> kỳ. Bộ chuyển đổi nhỏ này vẫn là nguồn chính cho tra cứu offline, trang `/time`
> và form nhắc việc; dữ liệu sự kiện được lấy riêng từ MCP server.

MCP firmware đăng ký `self.calendar.lunar` để hỏi ngày âm hôm nay và đổi ngày
hai chiều. Tool chạy hoàn toàn trên robot, dùng cùng thuật toán offline với
thẻ `/time`. Thao tác:

| `op` | Dữ liệu | Ví dụ câu lệnh |
| --- | --- | --- |
| `today` | Không cần ngày đầu vào; robot phải đồng bộ giờ | “Hôm nay âm lịch ngày mấy?” / “What is today's lunar date?” |
| `solar_to_lunar` | `day`, `month`, `year` theo dương lịch | “Ngày 25/12/2026 âm lịch là ngày nào?” |
| `lunar_to_solar` | `day`, `month`, `year` theo âm lịch; `leap_mode` là `auto`, `regular` hoặc `leap` | “Mùng 1 tháng 6 âm lịch năm 2025 rơi vào ngày nào?” |

Khi `leap_mode=auto` và cùng ngày/tháng/năm có cả tháng thường lẫn tháng
nhuận, tool trả `needs_clarification` cùng hai ngày dương để chatbot hỏi lại.
Không tự chọn tháng thường hay tháng nhuận thay người dùng. Ngày âm không tồn
tại (ví dụ ngày 30 trong tháng chỉ có 29 ngày) được từ chối. Phạm vi tra cứu là
1900–2100; truy vấn “hôm nay” yêu cầu đồng hồ robot đã đồng bộ.

Khi MCP trả kết quả tra cứu thành công, TFT hiện một tờ lịch âm toàn màn hình
trong 5 giây rồi trở về khuôn mặt robot. Màn hình này nhường quyền cho các chế
độ ưu tiên như báo thức, TV, nhạc, ảnh và QR; nếu một chế độ đó bắt đầu trong
lúc tờ lịch đang hiện, kết quả sẽ đóng và không bật lại sau đó. Trên trang `/time`,
khi chọn ngày giờ nhắc việc, nhãn ngay dưới ô ngày giờ tự tính và hiển thị ngày
âm tương ứng. Trang dùng `POST /api/time` với `op=lunar_date`; cùng bộ chuyển đổi
offline trên firmware bảo đảm kết quả nhất quán, không cần mạng hoặc microSD.

### 🎎 Tra cứu sự kiện âm lịch

MCP server đăng ký `lunar_calendar_events` cho câu hỏi về ngày lễ, ngày giỗ và
sự kiện văn hóa theo một ngày. Bỏ trống ngày để tra hôm nay theo
`Asia/Ho_Chi_Minh`; ngày cụ thể nhận `YYYY-MM-DD`, `DD.MM.YYYY`, `DD/MM/YYYY`
hoặc `DD-MM-YYYY`. Ví dụ: “Hôm nay có sự kiện âm lịch gì?”, “Ngày 2026-11-18 có lễ
gì?” hoặc “Ngày 25.09.2026 là ngày âm nào, có phải Tết Trung Thu không?”. Câu
“25.09.2026 tức Tết Trung Thu âm lịch là ngày mấy?” cũng phải gọi tool này với
ngày đã chuẩn hóa thành `2026-09-25`, không chọn công cụ đổi ngày offline chỉ vì
câu hỏi có cụm “ngày âm”. Tool trả ngày âm và sự kiện trong cùng một lần gọi để
chỉ hiện một tờ lịch trên TFT. Không gọi
tiếp `self.calendar.lunar` cho cùng yêu cầu vì nó sẽ thay màn hình bằng bản lịch
không có dữ liệu sự kiện. Backend lấy danh sách sự kiện tháng từ Nhật Nguyệt,
lọc theo ngày dương thực tế, giữ tối đa ba mục ngắn và cache kết quả trong sáu
giờ; nếu nguồn tạm lỗi có thể dùng cache cũ tối đa 24 giờ và đánh dấu `stale`.

Server gửi một lệnh Device Bridge `calendar.lunar.events` qua WSS đã xác thực,
gồm ngày dương và tối đa ba tiêu đề/icon nhỏ. Firmware kiểm tra dữ liệu, tự đổi
ngày dương sang âm bằng thuật toán offline hiện có rồi xếp việc vẽ vào
`Application::Schedule()`. TFT hiện tờ lịch toàn màn hình trong 5 giây, với
điểm nhấn đỏ son, vàng ấm, xanh ngọc, lớp nền khói tĩnh và họa tiết tiết chế;
trăng lưỡi liềm đánh dấu ngày âm, mặt trời đánh dấu ngày dương, icon sự kiện đổi
theo nhóm lễ hội.
Nếu có sự kiện, TFT chỉ hiện tên chính và icon tương ứng, không hiện dòng múi
giờ hoặc nhãn dự phòng; nếu API được hỏi nhưng không có mục trong ngày, card báo
rõ trạng thái đó. Robot không gọi HTTP, không parse payload lịch tháng và không
lưu danh sách sự kiện trong RAM/NVS.
TFT chỉ nhận lệnh khi đang ở giao diện khuôn mặt bình thường để không che
TV, ảnh, âm thanh hay các chế độ ưu tiên; MCP ACK cho biết lệnh đã được xếp.
Tra cứu chỉ ngày âm/dương vẫn dùng `self.calendar.lunar`; không phụ thuộc API.
Sự kiện online cần robot kết nối WSS và nguồn lịch truy cập được. Nhắc việc lặp
theo ngày âm chưa thuộc phiên bản này.

TFT dùng chữ số lớn vẽ bằng hình học, vòng tiến độ và nền gradient; tập trung
màu tím, nghỉ xanh lá, countdown xanh, báo thức cam, nhắc việc xanh dương.
Các nhãn dùng Noto Sans 14 px, bitmap 1-bit riêng trong board với đủ chữ Việt
hoa/thường và dấu; font theme làm fallback cho ngôn ngữ khác. Không cần tải
glyph từ server để hiện tiêu đề hoặc nội dung tiếng Việt. Có thể tái tạo font
bằng `scripts/generate_time_font.py`; giấy phép nằm tại `docs/fonts/NotoSans-OFL.txt`.
Thông báo đến hạn ưu tiên trên QR/media/ảnh sau boot; xác nhận hoặc hết 120
giây sẽ trả về nội dung đang hoạt động. Chuyển pha Pomodoro hiện thông báo
6 giây. Chạm đơn hoặc đôi khi có thông báo sẽ xác nhận trước các thao tác touch
thường. Chuông đọc từ microSD trong `/robot/sounds/ringtones`, lặp mỗi 10 giây khi robot idle và dùng âm lượng loa hiện tại (âm lượng 0 sẽ im lặng). Khi mount thẻ, firmware tự chuyển thư mục cũ `/robot/ringtones` vào vị trí mới. Nếu tên file đã tồn tại ở cả hai nơi, file ở vị trí mới được giữ nguyên và file cũ còn lại để tránh ghi đè. Đặt các file MP3:
`alarm.mp3` cho báo thức, `reminder.mp3` cho nhắc việc, `countdown.mp3` khi đếm ngược kết thúc, `pomodoro_focus.mp3` khi bắt đầu phiên tập trung, `pomodoro_break.mp3` khi chuyển sang giờ nghỉ, và `pomodoro_complete.mp3` khi hoàn tất Pomodoro. Nên giữ các đoạn ngắn khoảng 1-4 giây, không có lời nói và có âm sắc riêng dễ nhận biết: chuông báo thức rõ nhưng không giật mình, nhắc việc nhẹ, countdown một tiếng điểm, focus có nhịp mở đầu, break dịu và complete có cadence kết thúc. Nếu file thiếu hoặc SD chưa sẵn sàng, firmware tự dùng popup.ogg tích hợp; SD không phải điều kiện để chạy báo thức và nhắc việc. Khi đến hạn, nhạc/radio được yêu cầu dừng một lần; không tự phát tiếp. Trong lúc đang nghe/nói, thông báo vẫn hiện và chuông chờ idle để tránh chồng âm hội thoại.

Báo thức/nhắc việc cần đồng bộ giờ mạng trước khi tạo hoặc kích hoạt; sau mất
nguồn phải đồng bộ lại. Lịch trễ tối đa 10 phút sẽ báo bù, trễ hơn thì bỏ lần
đó và chuyển sang lần lặp kế tiếp (hoặc đánh dấu đã hoàn tất). Countdown và
Pomodoro dùng thời gian đơn điệu, không bị NTP chỉnh giờ nhưng không khôi phục
sau reboot. RAM và hàng đợi có giới hạn; không ghi NVS mỗi giây. Cần xác nhận
thực tế TFT, âm thanh, touch, reboot/NTP và chuyển pha trên robot.

## Cảm xúc, đôi mắt và chuyển động khi nói

Kho theme khuôn mặt có Classic Cyan, Candy Rose, Neon Violet và Pixel Mint; nhập gói JSON
nhỏ từ web vào `/robot/themes`, chọn bằng web hoặc MCP, giữ lựa chọn sau reboot/tháo SD.
Xem [hướng dẫn và workflow theme](docs/features/face-themes/README.md).


Dashboard có thẻ **Cảm xúc & màn hình đôi mắt**: bật/tắt đôi mắt, hoạt ảnh
mắt/miệng, theo cảm xúc hội thoại và chọn biểu cảm khi nghỉ. Bấm **Lưu & áp dụng**
để ghi cấu hình vào NVS `face_config/record` (bản ghi phiên bản 2). Khi nâng cấp,
bản ghi phiên bản 1 được chuyển sang Neutral mới làm mặt idle mặc định một lần;
ở sự kiện Boot Ready, mặt cũng được đặt lại về Neutral để không giữ biểu cảm boot.
Các tùy chọn khác được giữ nguyên. Sau đó, lựa chọn lưu trong dashboard hoặc bằng
touch tiếp tục được giữ sau reboot. Mặc định chuyển động tự động tắt, cường độ 60%.

Khi bật chuyển động, trạng thái speaking của màn hình kích hoạt một chuỗi nhịp
lắc lư. Emotion mới từ hội thoại chọn mẫu tương ứng; cùng cảm xúc không lặp
liên tục và yêu cầu mới bị bỏ qua khi một chuỗi đang chạy. Nhạc/radio dùng luồng
hiển thị riêng và không kích hoạt chuyển động hội thoại. Rời speaking sẽ dừng
chuỗi tự động. QR, boot console, phụ đề và màn hình phụ giữ luồng hiện có.

Các nút chạy thử kết hợp biểu cảm với 8 mẫu: lắc lư, xoay vòng, lùi+lắc,
giật mình, buồn, suy nghĩ, ngủ gật và tự tin. Chạy thử được phép khi tự động
đang tắt, dùng cường độ đã lưu; mỗi mẫu có 4 nhịp ngắn kèm khoảng dừng,
dưới 2 giây, biểu cảm thử trở về mặc định sau 2 giây. Nếu robot đang chạy
lệnh tay/routine/mẫu khác, API trả `409` thay vì chen ngang. Lệnh tay mới
hủy nhịp tự động; **Dừng robot** hủy và ngăn nhịp tự động chạy lại trong
lượt nói hiện tại. Lượt nói tiếp theo mới cho phép tự động trở lại.

Motor hiện điều khiển H-bridge bằng GPIO số, chưa có PWM: thanh **Cường độ**
20–100% chỉnh thời gian mỗi nhịp từ 120–280 ms, không phải tốc độ quay motor.
Không có cảm biến chống rơi; kê bánh xe khỏi mặt bàn khi thử. Đôi mắt hiện
là vector LVGL, được thiết kế lại theo 8 mẫu QGIF tại `docs/emoji sample`.
Các mẫu này là ảnh đơn sắc 128×64 kèm thời lượng frame, không phải GIF tiêu chuẩn.
Firmware tái hiện ngôn ngữ biểu cảm bằng nét vẽ thay vì nhúng toàn bộ animation.
Riêng **bình thường (Neutral)** không vẽ miệng: đôi mắt liếc chéo lên,
nhìn sâu xuống sàn rồi đảo sang bên với nhịp chuyển nhanh và dừng quan sát.
Độ lệch nhẹ giữa hai mắt cùng chớp đơn/chớp kép tạo vẻ tò mò, tinh nghịch;
chu kỳ khoảng 14 giây khi bật hoạt ảnh. Khẩu hình khi nói vẫn theo âm thanh.

Robot hỗ trợ 21 biểu cảm: bình thường, vui, buồn, giận, ngạc nhiên, buồn ngủ,
bối rối, lắng nghe, cười, yêu thích, chóng mặt, mất tập trung, tinh nghịch,
tự tin, ngáp, nháy mắt, đang nói, ăn ngon, khóc, ngại ngùng và ngầu. Buồn
(sad) khác khóc (crying); ăn ngon (delicious) và ngại ngùng (embarrassed) có
trạng thái riêng. Mắt cười cong, mắt khép khi cười, trái tim, mắt xoắn, lông
mày nghiêng, giọt nước mắt và miệng ngáp giúp phân biệt rõ từng trạng thái.
Có màu hồng phụ cho má/trái tim; màu sắc còn tùy theme.
`laugh`/`joy` khác `happy`, `confident`/`cool` có kính riêng; `love`, `dizzy`,
`distracted`, `devil`, `yawn` và `playful`/`wink` được nhận qua emotion hội thoại
và MCP `self.robot.set_emotion`. Gói lặp cùng emotion không đặt lại frame.
Khi speaking, khẩu hình vẫn lấy mức âm thanh; cảm xúc chỉ thay mắt/chi tiết,
không tạo thêm miệng cười chồng lên miệng nói. Tắt đôi mắt sẽ tạm dừng timer vẽ.

Nút **Xem biểu cảm · không chạy bánh xe** xem lựa chọn hiện tại trong 5 giây,
không ghi NVS, không gọi motor. Tùy chọn đôi mắt/hoạt ảnh vẫn được tôn trọng.
Sau đó phục hồi biểu cảm mặc định. Chỉ **Lưu & áp dụng** mới ghi lựa chọn mới.

HTTP adapter: `GET/POST /api/face_config` với `eyes`, `animation`,
`follow_emotion`, `motion` (boolean), `intensity` (20–100), `idle_emotion`
(0–15 theo thứ tự lựa chọn kể trên; 0–7 giữ nguyên ý nghĩa để tương thích NVS cũ).
`POST /api/face/preview` nhận `emotion` 0–15 để xem riêng màn hình;
`POST /api/emotion/preview` nhận `preset` 0–7 theo thứ tự nút chạy thử;
`POST /api/stop` hủy chuyển động. `RobotController` nối cấu hình và sự kiện
display với `RobotDrive`; timer chỉ hoạt động trong chuỗi chuyển động,
không tạo task mới và không chờ hoàn tất motor trong HTTP/audio/main loop.

## Màn hình chờ động

Dashboard có thẻ Màn hình chờ động để bật luân phiên, chọn thẻ khuôn mặt/lịch tiếp theo/thời
tiết, chọn thứ tự ngẫu nhiên hoặc tuần tự và đặt chu kỳ 5-120 giây. Thẻ khuôn mặt giữ nguyên
giao diện robot gốc; lịch và thời tiết mở thành trang toàn màn hình có màu nhấn riêng.
Cấu hình qua GET/POST /api/info_shuttle được lưu trong NVS. Radio, nhạc, TV, đồng hồ/đếm giờ,
hội thoại và các overlay TFT ưu tiên sẽ ẩn giao diện này và tạm dừng timer đến khi kết thúc hoặc
bị hủy. Lịch lấy từ bộ hẹn giờ nội bộ. Backend có thể gửi tóm tắt thời tiết qua WSS Device Bridge
bằng lệnh display.weather (trường summary, tối đa 192 byte UTF-8). Robot lấy dữ liệu hiện tại từ
provider Open-Meteo ở backend qua Device Bridge `weather.current`; backend cache theo địa điểm
15 phút, dùng vị trí đã lưu trên chính robot. Hồ Chí Minh chỉ là giá trị mặc định ban đầu trong NVS;
provider không cố định thành phố. Nếu tên thành phố trả nhiều kết quả, backend chọn thủ
đô `PPLC` khi tên khớp (ví dụ Hà Nội), còn trường hợp vẫn mơ hồ thì yêu cầu bổ sung tỉnh/thành.
MCP `self.robot.dynamic_main_screen.refresh_weather` xếp yêu cầu cập nhật bằng worker
nền khi người dùng yêu cầu, không chặn audio/UI. Điều khiển còn lại dùng các MCP tool
`self.robot.dynamic_main_screen.*`. Theme riêng cho thẻ Thời tiết xuất từ MyRobot Studio
vào `.packl`, lưu trong `/robot/wait-screens/` trên microSD và chọn tại Dashboard robot.
Có thể lưu nhiều pack, đổi lựa chọn và trở về giao diện mặc định. Xem
[workflow chi tiết](docs/features/info-shuttle/README.md).

## Quay chọn ngẫu nhiên qua MCP

Người dùng có thể yêu cầu chọn ngẫu nhiên từ 2-16 lựa chọn trong hội thoại, gồm tên người, hoạt động,
món ăn hoặc phương án bất kỳ. Ví dụ: “Chọn giúp tôi giữa đọc sách, đi dạo và nghe nhạc” hoặc “Pick
one for me: reading, walking, and listening to music.” MCP backend kiểm tra danh sách, chọn một mục
bằng bộ sinh ngẫu nhiên hệ thống và gửi lệnh `wheel.start` đến robot đích qua Device Bridge WSS.
TFT hiển thị vòng quay giảm tốc và hiệu ứng pháo giấy; sau khoảng 7 giây, màn hình trở về giao diện
trước đó. Tool trả lựa chọn thắng để trợ lý đọc kết quả. Tiếng Việt và English được hỗ trợ; nhãn
được giữ nguyên. Danh sách không được lưu trên robot; vòng quay không điều khiển motor và không che
QR, Live TV, đồng hồ/cảnh báo thời gian, Bluetooth hay nội dung audio đang phát. Chi tiết:
[workflow MCP và firmware](docs/features/name-wheel/README.md).

## Xem console log qua webserver

Trình duyệt gửi lệnh `start` sau khi WebSocket mở; firmware chỉ bật thu log
khi nhận lệnh này và trả `{"type":"log_ready"}`. Giao diện chỉ báo đang đồng bộ
sau xác nhận đó; nếu quá 5 giây chưa được xác nhận, giao diện báo lỗi và đóng
kết nối. Khi socket bị ngắt, cleanup của phiên HTTPD cũng tháo hook log.

Dashboard có mục **Console log robot**. Mặc định mục này tắt hoàn toàn. Khi
người dùng bấm **Bật xem console**, trình duyệt mới mở WebSocket tới
`/api/logs`; firmware lúc đó tạm móc vào `esp_log` và gửi các dòng log mới
phát sinh tới đúng phiên xem. Console không lưu lịch sử log, không tải lại log
cũ và giới hạn hàng đợi gửi để một đợt log dày không chiếm hết HTTP server.

Khi người dùng bấm tắt, đóng trang hoặc WebSocket lỗi, firmware tháo hook log
và dừng đồng bộ. Vì vậy lúc dashboard không xem console, không có kết nối,
bộ đệm console hay traffic console qua Wi-Fi. WebSocket này dùng chung HTTP port 80,
không có TLS/xác thực; chỉ dùng trong LAN tin cậy như các API robot khác.

Dashboard cũng có công tắc riêng **Lưu sự kiện hệ thống** để ghi nhật ký
chẩn đoán offline lên microSD. Tính năng mặc định tắt và chỉ lưu mã sự kiện
cố định (khởi động, trạng thái thẻ và lỗi I/O), không lưu prompt, transcript,
âm thanh hay dòng `esp_log` tự do. File nằm trong `/robot/logs/`, giới hạn
64 KiB và dọn file cũ hơn 7 ngày khi có lần ghi mới. Thẻ vắng/bận không làm
ảnh hưởng phát audio; xem [workflow và giới hạn](docs/features/diagnostics/README.md).

## Nguồn tham khảo cho các tính năng robot

Tham khảo [hudrucan/xiaozhi-desk-robot](https://github.com/hudrucan/xiaozhi-desk-robot) khi phát triển web chat, điều khiển, cảm biến và giao diện robot. Đối chiếu thiết kế và giao thức với upstream XiaoZhi, phần cứng của board này và backend đang dùng trước khi áp dụng; không sao chép GPIO/board identity hay giả định server tùy biến của dự án tham khảo tương thích tenclass.net.

## Build và kiểm thử

Board chọn qua `config.json` → `scripts/build.py` → `main/Kconfig.projbuild` → `main/CMakeLists.txt`. Dùng ESP-IDF 6.1 nếu có; tối thiểu 6.0.1, không hỗ trợ 5.x. Trong Windows terminal của dự án, kích hoạt môi trường trước khi build:

```powershell
idf-init
.\kynangso-build-firmware.bat
```

Lệnh build kiểm tra bản refactor, giữ wake word Jarvis đang được chọn:

```powershell
idf-init
python scripts/build.py kynangso-robot --name kynangso-robot --language vi-VN --wake-word wn9_jarvis_tts
```

`--language` và `--wake-word` là lựa chọn khi build; không đưa chúng vào
`config.json` của board. Build thành công chưa thay thế kiểm tra trên robot.

Để chọn/build variant từ đầu, sau `idf-init` chạy `python scripts/build.py --list-boards` và `python scripts/build.py kynangso-robot --name kynangso-robot --language vi-VN`. Script variant có thể thay đổi `sdkconfig` và trạng thái build cục bộ. Có thể dùng `kynangso-build-firmware.bat` và `kynangso-flash-firmware.bat` sau khi kiểm tra đường dẫn ESP-IDF và cổng COM. Output firmware ở `build/`.

Kiểm tra host/style: `python -m unittest discover -s scripts/tests -v`, `git diff --check` và `clang-format --dry-run -Werror` với các file C/C++ đã sửa. Không sửa thủ công `build/`, `managed_components/`, `components/`, `sdkconfig*` hay file generated/vendor.

Module N16R8 dùng flash 16 MiB và PSRAM 8 MiB. Variant kế thừa flash 16 MiB
từ `sdkconfig.defaults`, chọn CSV riêng
`main/boards/kynangso-robot/partitions/16m.csv`; giữ nguyên board identity.
Không sửa bảng phân vùng chung của board khác.

| Phân vùng | Offset | Dung lượng | Vai trò |
| --- | --- | --- | --- |
| `nvs` | `0x9000` | 64 KiB | Wi-Fi và cấu hình bền vững, gấp 4 lần bản cũ |
| `otadata` | `0x19000` | 8 KiB | Metadata chọn OTA slot |
| `phy_init` | `0x1b000` | 4 KiB | Vùng PHY |
| `ota_0` | `0x20000` | 4.128.768 byte (3,9375 MiB) | Firmware slot 0 |
| `ota_1` | `0x410000` | 4.128.768 byte (3,9375 MiB) | Firmware slot 1 |
| `assets` | `0x800000` | 8 MiB | Assets/font/model dùng bởi firmware |

Mỗi OTA slot tăng 1 MiB so với bảng 8 MiB cũ. Tên/subtype `assets` giữ theo
pipeline assets hiện có, không phải filesystem SD để người dùng chép file vào.
Nâng flash không tăng RAM nội hoặc PSRAM; thẻ SD tiếp tục chứa nhạc, ảnh và
tài nguyên tùy chọn. Bộ nhớ runtime cần đo riêng trước khi thay buffer/allocator.

Kiểm tra ngày 22/10/2026: ESP-IDF 6.1 build thành công bằng batch, firmware
2.998.720 byte; mỗi OTA slot còn 1.130.048 byte (khoảng 27%, so với khoảng 3%
trong slot cũ). Assets sinh ra 561.019 byte, vừa partition 8 MiB. CSV đã qua
kiểm tra ESP-IDF và 24 host checks về build/board selection đạt; chưa flash
hoặc xác nhận NVS/OTA trên phần cứng trong lần kiểm tra này.

**Lần đầu chuyển từ bản 8 MiB sang 16 MiB:** nạp qua USB/serial cả bootloader,
partition table, OTA metadata, firmware và assets; OTA ứng dụng không chuyển
được bảng phân vùng này. NVS vẫn bắt đầu tại `0x9000`, nhưng phần mở rộng
`0xd000..0x18fff` chứa metadata/PHY cũ nên phải dọn một lần trước khi flash.
Chỉ áp dụng quy trình dưới đây khi robot đang dùng bảng cũ
`partitions/v2/8m.csv` với NVS 16 KiB, `otadata=0xd000`, `assets=0x600000`.
Không lặp lại bước erase khi robot đã chạy bảng mới vì vùng đó đã thuộc NVS.
Thực hiện liên tiếp bước erase và flash, không khởi động firmware cũ ở giữa.

Sau khi build thành công, đóng serial monitor; thay `COM6` nếu cổng thực tế khác.
Sao lưu toàn bộ 8 MiB flash cũ ra thư mục cá nhân, kiểm tra lệnh thành công và
file đúng 8.388.608 byte trước bước erase. Backup có thể chứa mật khẩu/token;
không commit, upload hoặc chia sẻ file này.

```powershell
idf-init
$backupDir = Join-Path $env:LOCALAPPDATA 'KyNangSo\backups'
New-Item -ItemType Directory -Force -Path $backupDir | Out-Null
$backupPath = Join-Path $backupDir ('flash-8m-' + (Get-Date -Format 'yyyyMMdd-HHmmss') + '.bin')
python -m esptool --chip esp32s3 --port COM6 --after no-reset read-flash 0 0x800000 $backupPath
if ($LASTEXITCODE -ne 0 -or (Get-Item -LiteralPath $backupPath).Length -ne 0x800000) { throw 'Backup flash khong hoan tat; dung nang cap.' }
# Chỉ chạy một lần trên bảng 8 MiB cũ đã xác nhận ở trên:
python -m esptool --chip esp32s3 --port COM6 --after no-reset erase-region 0xd000 0xc000
if ($LASTEXITCODE -ne 0) { throw 'Khong don duoc vung mo rong NVS; dung nang cap.' }
idf.py -p COM6 flash monitor
```

Lệnh erase chỉ xóa phần mở rộng, giữ nguyên 16 KiB NVS gốc tại
`0x9000..0xcfff`; flash sẽ ghi OTA metadata mới tại `0x19000`, firmware tại
`0x20000` và assets tại `0x800000`. Không dùng `erase-flash` nếu muốn giữ cấu hình.
Sau khi chuyển thành công, các lần nạp tiếp dùng `kynangso-flash-firmware.bat`
như bình thường. Muốn giữ NVS, dùng `idf.py flash` nạp từng image theo manifest;
merged image có padding phủ vùng NVS nên có thể xóa cấu hình dù dùng bảng mới.
Không flash lại bảng cũ 8 MiB lên robot đã chuyển.
OTA về sau cũng phải dùng ứng dụng build với cấu hình 16 MiB mới.
Backup là điểm khôi phục khi cần trở lại bản cũ; không restore nó vào bảng mới
như một bản cập nhật ứng dụng.

Kiểm tra sau flash: log nhận flash 16 MiB/PSRAM 8 MiB, bảng phân vùng đúng,
Wi-Fi/cấu hình OLED/TFT/âm lượng còn giữ, assets load thành công, MCP kết nối,
SD mount và phát MP3. Kiểm chứng OTA/rollback riêng trên robot; build thành công
chưa xác nhận các bước phần cứng này.

Đợt microSD đã kiểm tra build ESP-IDF 6.1 bằng batch, định dạng C/C++ và diff;
48 host checks về board/build/language/CI selection đã đạt. Kiểm tra JavaScript
bằng DOM/API giả lập đã qua tên UTF-8, upload nhiều khối đúng offset và dọn file
tạm khi upload lỗi. Đây không phải kiểm thử thẻ thật. Bộ host test đầy đủ chưa
đạt trên Windows: còn ca bị khóa thư mục tạm, lỗi chạy Bash và thiếu compiler
C++ host; không coi các ca đó là pass.

Test nhận diện nhạc/lyrics nằm tại `tests/music_session_test.cc`, chạy trên
host bằng C++23 cùng `features/media/robot_music_session.cc` (không được compile vào firmware).
Test replay marker/tên bài/lời trong log tenclass, giới hạn UTF-8 và reset sau
khi kết thúc bài. Khi thêm file `.cc` hoặc `.c` mới vào board, khai báo trong
`board_sources.cmake`, rồi build bằng `kynangso-build-firmware.bat` để CMake cập nhật danh sách source.

## Cần xác nhận trên phần cứng

- Nâng bánh khỏi mặt đất, kiểm tra Forward/Backward và Left/Right với lệnh ngắn, Stop và timeout. Chọn ánh xạ A/B theo cách đấu, rồi điều chỉnh hai cờ đảo chiều theo thực tế. Kiểm tra nhiệt độ driver/motor và nguồn cấp riêng cho motor.
- Kiểm tra góc OLED 0/180 và TFT 0/90/180/270, sau khi khởi động lại, cả khi NVS có cấu hình lỗi. TFT 240×240 vẫn vuông ở mọi góc.
- Kiểm tra micro, loa, wake/VAD, phát/ngắt audio, reconnect Wi-Fi/protocol và WebSocket/MQTT-UDP; kiểm tra partition và OTA trên board thật. Build thành công không thay thế kiểm thử phần cứng.

## Trạng thái kế hoạch

Các tính năng trong kế hoạch hiện tại đã được hiện thực ở mức mã nguồn: điều
khiển motor và routine qua webserver/MCP, OLED clock/marquee/status, hiển thị
IP khi boot, mắt robot cyan có animation, boot console, audio starting/wake,
Audio Visualizer theo PCM playback và hiển thị QR thanh toán trên TFT. QR mặc
định giữ trên màn hình 30 giây và có thể cấu hình thời gian từ 5 đến 120 giây
qua MCP. Visualizer hiển thị phổ tần FFT thật, chỉ khi nhạc/radio có PCM thực
sự phát ra loa; không bật vì boot sound, beep, thông báo hoặc giọng chatbot.
Màn hình chatbot giữ mắt cyan và miệng đóng/mở theo mức âm thanh TTS; miệng
tự khép khi im lặng hoặc chuyển sang listening/idle. Đây là animation theo
âm lượng, không phải lip-sync theo âm vị. Nhạc tenclass qua tool `play_music`
còn hiển thị tên bài và lời theo từng câu server gửi; metadata tác giả chưa
có trong payload hiện tại. Giao diện visualizer dùng palette
gradient nhiều màu trên nền midnight; màu cyan chỉ giữ cho robot eyes và các
UI đã được thiết kế riêng theo nhận diện của robot.
Phổ tần được neo thấp hơn, trong khoảng giữa thời lượng phát và vùng lời hiện
tại; chiều cao được giới hạn để không đè lên thanh tiến độ hoặc dòng thời lượng.

Các mục còn trong phần “Cần xác nhận trên phần cứng” là kiểm thử thực tế, không
phải tính năng chưa triển khai. Cần flash firmware mới trước khi kiểm tra các
thay đổi trên robot.

## MCP va routine robot

Firmware được tổ chức theo trách nhiệm, tập trung các phần riêng của sản phẩm
trong thư mục board này. `kynangso_robot.cc` là nơi khởi tạo phần cứng và nối
các module; các tính năng không đọc ngược vào board qua biến global.

| Module | Trách nhiệm |
| --- | --- |
| `robot_controller.*` | Một đường xử lý chung cho lệnh HTTP và MCP; kiểm tra yêu cầu, lưu cấu hình rồi chuyển việc cập nhật UI/phần cứng sang task phù hợp. |
| `robot_settings.*` | Nguồn duy nhất cho schema, giá trị mặc định, validation và migration của NVS motor/OLED/TFT/âm thanh boot. |
| `secondary_display.*` | Sở hữu OLED SSD1306, I2C, framebuffer, mutex, task cập nhật và nội dung IP/boot/clock/marquee/status. |
| `oled_display_controller.*`, `display/oled/oled_clock_font.h` | Vẽ bitmap, ký tự tiếng Việt và emoji lên framebuffer; không đọc NVS hoặc xử lý HTTP/MCP. |
| `web_server.*`, `robot_mcp_tools.*` | Adapter nhận đầu vào, kiểm tra JSON/tham số và gọi controller; giữ tên route/tool hiện có. |
| `web_chat_bridge.*` | Giữ một phiên prompt, request ID, trạng thái từ MCP consume đến TTS hoàn tất và timeout đồng bộ 30 giây. |
| `kynangso_robot_display.*`, `robot_eyes.*` | Điều phối màn TFT và vẽ mắt/boot console/QR/visualizer. |
| `robot_screen_layout.*` | Layout màn hình thường: vùng face độc lập với renderer và vùng thông tin bên dưới cho hội thoại/hint. |
| `robot_spectrum.*` | FFT 512 điểm, Hann window, loại DC, 12 dải bass→treble và mức RMS điều khiển miệng; dùng lại `espressif/dl_fft` có sẵn. |
| `robot_music_session.*` | Nhận diện marker tool nhạc tenclass trong `sentence_start`, giữ tên bài/lời hiện tại/dòng trước với giới hạn UTF-8; không thay giao thức hay đoán nhạc từ nội dung người dùng. |
| `robot_qr_code.*` | Mã hóa text/URL thành QR động bằng Nayuki có sẵn trong LVGL, kiểm tra UTF-8, giữ ma trận module 1-bit; không tải ảnh hoặc tạo thông tin ngân hàng. |
| `robot_drive.*` | Điều khiển motor, timeout và routine; nhận cấu hình từ controller thay vì tự đọc NVS. |
| `sd_storage.*` | Sở hữu SPI2/thẻ/FatFs, worker mount và đo dung lượng; kiểm tra đường dẫn, tuần tự hóa file I/O, upload tạm và tháo thẻ. |
| `sd_web_server.*`, `web/ui/sd_web_ui.h` | Trang `/storage`; một worker async có stack 8 KB được tạo khi đăng ký route và tái sử dụng cho trạng thái, danh sách, thư viện, upload/download và thao tác ghi. Khi cấu hình hỗ trợ, stack worker nằm trong PSRAM để chừa SRAM nội bộ cho task phát audio; không tạo task mới cho từng request hoặc chạy SD I/O trên HTTP/audio/LVGL task. API trạng thái trả thêm SRAM nội bộ, block lớn nhất và stack còn trống để chẩn đoán. |

### Phát nhạc từ microSD bằng MCP

Nhạc được lưu **một bản duy nhất, trực tiếp trong `/robot/music/`**, ví dụ
`/robot/music/Sơn Tùng M-TP - Em của ngày hôm qua.mp3`. Không cần thư mục ca sĩ,
album hoặc thể loại. Firmware tự tạo `/robot/music` sau mount nếu thẻ ghi được.
Index bỏ qua thư mục con, file ẩn, file rỗng và file upload tạm; file đã nằm ở nơi
khác cần được người dùng chuyển vào folder này để tìm bằng MCP. Duyệt/phát file
theo path qua trang quản lý thẻ vẫn dùng được như trước.

Luồng upload: chọn một hoặc nhiều file trên `/storage` → MP3/Ogg/Opus tự tải vào
`/robot/music` → ghi đủ file tạm, sync và rename → đánh dấu index cần cập nhật →
worker `robot_sd` đọc metadata và công bố catalog trong PSRAM. Ảnh và file khác
vẫn tải vào thư mục đang mở. Webserver không giải mã nhạc hoặc đọc ID3 trong lúc
nhận từng chunk HTTP. Chỉ file hoàn chỉnh mới được index; tên trùng vẫn bị từ chối.

Metadata MP3 ưu tiên ID3v2.3/2.4 (`TIT2`, `TPE1`, `TALB`, `TCON`), có đọc
UTF-8/Latin-1/UTF-16. Mỗi trường thiếu dùng tên file theo thứ tự:
`Ca sĩ - Tên bài - Album - Thể loại.mp3`. Album/thể loại có thể bỏ trống; tên file
chỉ có tên bài vẫn hợp lệ. Ví dụ `Lệ Quyên - Duyên phận -  - Trữ tình.mp3` cho
phép tìm `artist=le quyen`, `genre=tru tinh` dù không có ID3. Thông tin không có
trong tag hoặc tên file sẽ để trống; robot không tự đoán ca sĩ, album, thể loại.
Tránh dùng dấu phân cách ` - ` bên trong từng trường. Ogg/Opus hiện dùng tên file,
chưa đọc Vorbis comments; chưa đọc ID3v1/v2.2.

Parser bỏ qua frame ảnh bìa bằng seek để đọc được text nằm sau ảnh; giới hạn
tag 4 MiB, 256 frame và 1 KiB mỗi frame text. Tag có unsynchronisation/extended
header, frame nén/mã hóa hoặc text vượt giới hạn sẽ dùng fallback tương ứng.
Không đọc/cache ảnh bìa. Một số mã genre ID3 dạng số (0–79, ví dụ `(17)` là Rock)
được chuẩn hóa khi tìm; giá trị gốc vẫn được trả trong metadata.

Catalog chứa tối đa **512 bài**, cấp phát khoảng **360 KiB PSRAM**; lúc thay
snapshot có thể cần khoảng gấp đôi. Worker quét tối đa 4096 entry trong folder
phẳng sau mount và sau upload/xóa nhạc. Không ghi catalog xuống thẻ. Mất nguồn
sẽ dựng lại sau mount. Nếu thiếu PSRAM hoặc lỗi đọc, trạng thái index là `error`
và có thông báo; có thể yêu cầu cập nhật lại. Khi có file SD đang mở để phát
hoặc upload chưa xong, việc cập nhật được hoãn; đóng file/hủy upload sẽ đánh thức
worker. Khi idle, worker ngủ chờ notification, không quét thẻ định kỳ.

Metadata sửa tay được lưu riêng trong sidecar `/robot/music/.metadata.json`, mỗi mục
gắn bằng tên file trong folder cố định `/robot/music` và chỉ chứa override
ca sĩ/album/thể loại, ví dụ `{"name":"Bai-hat.mp3","artist":"Ca sĩ"}`;
không lặp lại prefix `/robot/music/` trong từng record. File này được hiển thị
trong danh sách của trình quản lý thẻ nhớ. Sidecar cũ dùng khóa `path` với full
path vẫn được đọc; lần lưu metadata kế tiếp sẽ chuyển các record cũ sang `name`.
Khi mount hoặc cập nhật thư viện, worker đọc sidecar một lần rồi ghép theo thứ tự **override →
ID3 → tên file** vào catalog RAM; các lần tìm kiếm/phát album/phát ca sĩ vẫn chỉ
tra RAM. Lưu từ web cập nhật catalog hiện tại ngay và ghi sidecar qua file tạm,
đồng bộ rồi đổi tên có backup. Nút **Khôi phục** xóa override của bài và dựng lại
metadata từ ID3/tên file. Xóa một bài khỏi thư viện cũng xóa override tương ứng.

`sd_search(query?, artist?, album?, genre?, limit=5)` tìm hoàn toàn trên snapshot
RAM, không lấy mutex SD và không đọc metadata lại. Tìm không phân biệt hoa/thường,
có dấu/không dấu tiếng Việt (kể cả dạng combining), chuẩn hóa dấu câu/khoảng trắng.
Bộ lọc ca sĩ/album/thể loại kết hợp bằng AND. Genre có thể chứa nhiều giá trị,
ví dụ `Pop; Rock`; tìm `rock` vẫn khớp. `nhạc trữ tình` khớp `Trữ tình`.
Ưu tiên title trùng chính xác → bắt đầu bằng query → chứa query → artist →
album/genre → tên file. Đồng điểm sắp theo path để kết quả ổn định. Query rỗng
liệt kê tối đa 10 bài theo path; không tự phát ngẫu nhiên. Mỗi bộ lọc tối đa 96
byte UTF-8. `truncated=true` nghĩa là còn kết quả hoặc catalog đã chạm giới hạn;
thu hẹp bộ lọc không khôi phục bài chưa được index.

Web có nhóm **Thư viện nhạc**: trạng thái/số bài, nút mở folder nhạc, bộ lọc
theo tên/từ khóa, ca sĩ, album, thể loại và metadata đang thiếu; nút Phát theo
kết quả và nút **Cập nhật thư viện**. Kết quả có thể phân trang 25 hoặc 50 bài;
các thao tác từng dòng dùng icon có tooltip/nhãn trợ năng để bảng gọn hơn.
Bấm tiêu đề cột tên bài, ca sĩ, album, thể loại hoặc thời lượng để sắp xếp tăng/
giảm dần; đồng điểm vẫn theo path để kết quả ổn định. Mặc định tìm kiếm xếp theo
độ phù hợp. API tương ứng:

Tra cứu album trên thẻ dùng `sd_search(query="", album="tên album")`; yêu cầu nghe
cả album dùng MCP `sd_album_play(album="tên album")`; nghe toàn bộ nhạc của ca sĩ
dùng `sd_artist_play(artist="tên ca sĩ")`. Robot phát danh sách khớp metadata theo
thứ tự đường dẫn rồi tự chuyển bài sau khi track kết thúc. Album lấy từ
ID3 `TALB` hoặc phần album trong quy ước tên file. Nếu thiếu metadata, robot không
thể nhận diện album. `sd_play` vẫn phát một track; `sd_stop` dừng cả chuỗi album.
Nếu catalog bị giới hạn 512 bài, phát album bị từ chối để tránh bỏ sót bài.

- `GET /api/storage?op=music_player`: trả bài SD đang phát, vị trí `position_ms`
  theo tiến độ audio ra loa và `duration_ms` lấy từ ID3 `TLEN` hoặc tính từ
  frame MP3 nếu file không có `TLEN`.
- TFT music player: khi phát bài có duration, hiển thị thanh tiến trình và thời gian hiện tại/tổng; vị trí lấy từ audio thực tế ra loa và cập nhật tối đa mỗi giây. Radio trực tiếp hoặc bài không có duration sẽ ẩn thanh; player không hỗ trợ tua.
- Kết quả `music_search` và MCP `sd_search` cũng có `duration_ms`; chỉ bằng `0`
  khi tag và thông tin frame/bitrate MP3 đều không đọc được.
- `POST /api/storage?op=music_next`: chuyển theo path kế tiếp trong catalog; hết
  danh sách thì quay về bài đầu. Chỉ nhận khi đang phát nhạc SD.
- `GET /api/storage?op=music_search&query=...&artist=...&album=...&genre=...&offset=0&limit=25&sort=relevance&direction=asc&missing=...`:
  hỗ trợ offset, limit 1-50, `sort=relevance|title|artist|album|genre|duration`,
  `direction=asc|desc`, và `missing=any|artist|album|genre` (bỏ trống để lấy mọi
  bài). Trả `results`, `offset`, `limit`, `total` trong các bài đã index,
  `has_more` và `catalog_truncated`; MCP `sd_search` vẫn giữ giới hạn riêng.
- `POST /api/storage?op=music_reindex`: yêu cầu dựng lại bất đồng bộ; nếu đang
  phát SD thì chờ đến khi dừng. Dùng sau khi chép/chỉnh file trực tiếp trên thẻ
  (mount lại cũng dựng index).
- `POST /api/storage?op=music_metadata&path=...&artist=...&album=...&genre=...`:
  lưu ba trường sửa tay, cho phép để trống từng trường; catalog RAM cập nhật ngay.
- `POST /api/storage?op=music_metadata_reset&path=...`: bỏ override của bài và
  dựng lại index từ ID3/tên file. Bảng thư viện có nút **Lưu metadata** và
  **Khôi phục** cho từng bài.


- HTTP status và MCP `sd_status` có thêm `music_root`, `music_index_state`
  (`unavailable/dirty/indexing/ready/error`), `music_index_message`, `music_tracks`,
  `music_truncated`, `music_generation`. Generation tăng sau mỗi lần index thành
  công. Khi chưa `ready`, search báo bận thay vì trả catalog cũ.
- Browser chỉ poll có giới hạn sau yêu cầu cập nhật/upload; không poll liên tục
  khi idle. Bấm Làm mới để kiểm tra lại khi cần.

Chatbox dùng MCP `sd_search` → `sd_play` cho một track, `sd_album_play` cho cả album,
hoặc `sd_artist_play` cho toàn bộ nhạc theo ca sĩ; `sd_stop` dừng chuỗi phát. Lệnh
`sd.album.play`/`sd.artist.play` chạy qua device-bridge WSS
đã xác thực; audio vẫn đọc trực tiếp từ thẻ nhớ;
backend chỉ chuyển lệnh và metadata, không nhận byte audio. `sd_play` và nút Phát
web lấy title/artist/album từ catalog để hiển thị TFT; metadata title/artist do
MCP cung cấp sẽ ghi đè nếu khác rỗng. `queued` chỉ xác nhận xếp lệnh. Player chung
`SdAudioInput → NotifyPlayer → AudioStreamDecoder → AudioService` đọc trực tiếp
MP3/Ogg Opus, giữ visualizer và cơ chế dừng/hủy hiện có. Web player hiển thị
thời gian hiện tại/thời lượng và thanh tiến trình. Index ưu tiên ID3 `TLEN`, sau
đó dùng số frame Xing/Info, bitrate CBR hoặc mẫu bitrate rải trên file VBR để
tính thời lượng mà không giải mã toàn bộ audio. Nút **Bài tiếp theo** chọn path kế tiếp theo thứ tự từ điển,
quay về bài đầu sau bài cuối; không tự phát bài kế tiếp khi track kết thúc.

Khi phát file cục bộ từ SD, worker `NotifyPlayer` dùng stack 8 KiB trong PSRAM nếu
cấu hình hỗ trợ, tránh yêu cầu một block SRAM nội liền 8 KiB. Nếu không cấp được
stack PSRAM, firmware thử lại bằng SRAM nội; lỗi tạo task ghi heap nội lớn nhất và
PSRAM còn trống. Reader SD chỉ mở/đọc/đóng file, không ghi flash/NVS.

Callback WSS chỉ sao chép frame vào queue có giới hạn; tìm catalog chạy trên task
`device_bridge`, còn đọc metadata chạy ở worker SD. Việc index không chạy khi
SD đang phát, tránh giữ mutex I/O làm đói reader âm thanh. Cần kiểm tra trên robot:
mount/thẻ rỗng, upload nhiều bài, tag/filename fallback, tìm theo từng bộ lọc
có dấu/không dấu, tìm khi đang phát, reindex rồi dừng, xóa và mount lại, thẻ vượt
512 bài, báo lỗi PSRAM/SD. Build thành công không xác nhận âm thanh thực tế.

Kiểm tra ngày 25/10/2026: variant `kynangso-robot`, ESP-IDF 6.1, vi-VN,
wake-word `wn9_hilili_tts` build thành công; binary `0x2f4dd0` byte, OTA slot
còn `0xfb230` byte (25%). Kiểm tra JavaScript bằng DOM/fetch giả lập đạt cho
bốn bộ lọc, render metadata dạng text, phát đúng path, upload `.MP3` vào folder
cố định và chờ generation mới khi reindex. Kiểm tra discovery/call MCP phía
service đạt (1 test); clang-format và diff whitespace đạt. Chưa flash robot,
chưa kiểm tra parser với bộ file SD thực tế hoặc đo thời gian tìm/hụt tiếng.

Luồng đổi chế độ OLED từ web và từ giọng nói đều là
`HTTP/MCP → RobotController → RobotSettings → Application::Schedule → SecondaryDisplay`.
NVS được lưu trước khi báo đã nhận cấu hình; việc khởi tạo lại panel chạy ở
main task và được tuần tự với task OLED bằng mutex. Phản hồi “scheduled” xác
nhận yêu cầu đã được nhận, không xác nhận panel đã cập nhật xong. Văn bản OLED
tạm thời chỉ thay nội dung runtime, không ghi đè marquee đã lưu.

Các namespace/key NVS `motor_config`, `oled_config`, `tft_config` và
`boot_sequence` được giữ nguyên, gồm migration góc TFT cũ và âm lượng boot cũ.
QR mới dùng namespace `qr_config`, key `record`: một blob version 1 chứa
payload/caption để không ghép nhầm payload mới với caption cũ khi lỗi ghi.
Không có record thì dùng bitmap gốc; record lỗi/schema lạ thì từ chối hiện
QR thanh toán thay vì âm thầm đổi người nhận. Dữ liệu NVS/HTTP không được
mã hóa bởi tính năng này; chỉ dùng LAN tin cậy, không forward cổng 80.
Tên Wi-Fi provisioning/hostname `KyNangSo-Robot` do board cung cấp qua hook;
các board Wi-Fi khác vẫn dùng mặc định của XiaoZhi.

`RobotScreenLayout` bố trí màn hình thường thành `FaceRegion` ở trên và
`InfoRegion` ở dưới. Với font Noto Sans 14 px mặc định, vùng thông tin dành
khoảng ba dòng, tự xuống dòng và cuộn dọc khi câu dài hơn vùng hiển thị.
Face renderer nhận vùng chứa/kích thước riêng; các biến thể cảm xúc sau này
có thể thay mắt robot mà không phải thay layout thông tin. Animation mắt và
miệng được tính trong vùng face, không che text.

Text hội thoại tiếp tục dùng flow `tts.sentence_start → SetChatMessage` hiện
có; sau bước nhận diện nhạc tenclass, text thông thường được đưa vào vùng
thông tin. Đây là một ô nội dung hiện tại, không lưu lịch sử chat. `ClearChatMessages`
khi về idle xoá nội dung; câu mới thay câu trước. Cấu hình ẩn subtitle áp dụng
cho text hội thoại. Hint wakeword là hướng dẫn hệ thống riêng, vẫn hiện khi
ẩn subtitle, lấy đúng các từ đánh thức đang hoạt động từ audio engine.

Sau activation thành công và cleanup idle hoàn tất, `Application` gọi hook
`Display::ShowStartupHint`; board render hint vào `InfoRegion` trong 5 giây.
Display thông thường giữ fallback chat message của upstream. Chuyển khỏi idle,
alert/text mới hoặc một màn full-screen thay thế sẽ huỷ hint. Timer chỉ xoá
hint còn thuộc sở hữu của nó, không xoá câu TTS/alert mới và không khôi phục
hint khi đóng QR. Tên bài, lời nhạc, QR caption và boot log tiếp tục thuộc màn
hình riêng; OLED phụ không nhận hint hay text hội thoại qua layout này.

TFT chỉ chọn một chế độ từ trạng thái hiện tại, theo thứ tự ưu tiên
`QR thanh toán → boot console → audio visualizer → robot eyes`. QR hết hạn
khôi phục chế độ phù hợp lúc đó; status/emotion không tự giành quyền hiển thị.
Visualizer bị chặn trong giai đoạn boot. Core chuyển cửa sổ PCM mới nhất qua
mailbox có kích thước cố định, cập nhật UI tối đa 25 lần/giây; không xếp thêm
một callback vào hàng đợi main task cho từng PCM frame. Timer one-shot chỉ
được hẹn khi có frame chờ; lúc idle không có timer visualizer chạy định kỳ.
Các display khác không đăng ký capability visualizer sẽ không nhận callback
PCM phục vụ tính năng này.

Tham khảo cách `develop_vn` gắn spectrum với vòng đời media player, nhưng
không nhập nguyên player hay tạo task FFT riêng. Packet được gắn nguồn nội
bộ `Conversation`/`Effect`/`Notification`/`Media`, giữ qua bước decode/resample;
định dạng WebSocket và MQTT/UDP không đổi. Player chung nhận radio qua
`radio.start`/`POST /api/radio/start`, còn track qua `media.play` hoặc
`POST /api/media/play` với metadata và subtitles có mốc thời gian. `/api/notify`
vẫn dành cho thông báo; firmware không chứa provider, station ID hay logic Zing.
MCP truyền nguyên byte MP3 hợp lệ để giảm CPU chuyển mã; codec khác/HLS vẫn dùng
Opus. Bitrate MP3 được giữ nguyên nên 128 kbps có thể tốn băng thông hơn Opus mono
48 kbps cũ. Flash firmware hỗ trợ MP3 trước khi nâng MCP service. Hai sơ đồ
music/radio trong docs đã cập nhật theo nhánh passthrough/fallback này.

MCP sở hữu tìm kiếm, resolve URL, chính sách passthrough MP3/chuyển đổi Opus và LRC; Zing client
Python được tích hợp ngay trong MCP server. Radio dùng
`radio_search` cùng lifecycle `radio.start`/`radio.stop` riêng. Track có thể
được thay hoặc dừng bằng `media.play`/`media.stop` và chờ hội thoại hiện tại về
idle trước khi bắt đầu. Giới hạn firmware là tối đa 48 dòng lyric, 96 byte mỗi
dòng và body HTTP 8 KiB.
Luồng tenclass tích hợp có ngoại lệ quan trọng: `search_music`/`play_music`
phát nhạc qua cùng transport TTS, nên state machine vẫn là `speaking`. Custom
board nhận diện đúng marker assistant `% play_music...` (không phải
`search_music` hay câu nói nhắc tên tool); chỉ khi có PCM mới bật spectrum,
TFT hiện `Music`, không đổi state sang radio. Tên bài dạng `《...》` đi vào dòng
tiêu đề; các `sentence_start` tiếp theo đi vào vùng lyrics, giữ thêm một dòng
trước. Khi tạm thiếu PCM vẫn giữ session/lời; listening/idle/error/boot mới
xóa session, tránh TTS kế tiếp bị coi nhầm là nhạc. Marker `stop_music` và
`pause_music` cũng xóa session. Đây là adapter theo marker hiện có của backend,
không phải phân loại giọng/nhạc bằng DSP; nếu backend đổi marker hoặc không
gửi marker, cần metadata media rõ ràng thay vì đoán từ thời lượng/tiếng Trung.

Lyrics dùng font Noto hiện tại và glyph push có sẵn, được cập nhật khi server
gửi từng câu (không phải karaoke theo từ hay đồng bộ chính xác đồng hồ PCM).
Không tải LRC trùng, không lưu cả bài: title tối đa 192 byte UTF-8, mỗi dòng
lời tối đa 384 byte, giữ hai dòng; cắt tại biên ký tự. Ký tự ngoài font vẫn cần
glyph do server cung cấp. QR tiếp tục ưu tiên cao hơn; trong lúc QR hiện, lời
vẫn cập nhật để khi QR hết hạn hiển thị nội dung mới nhất.

PCM media hoặc nhạc tenclass đã nhận diện bật spectrum; PCM hội thoại thường
chỉ điều khiển miệng. Audio task
copy tối đa 512 mẫu mono (1 KiB); FFT/render chạy trên main task tối đa 25 FPS,
không cấp phát mỗi frame. FFT theo sample rate thực, 12 dải 40 Hz–16 kHz bị
giới hạn bởi Nyquist; ở 24 kHz độ phân giải khoảng 47 Hz. Attack nhanh, decay
mượt và thang dBFS cố định tránh khuếch đại nhiễu khi im lặng. Không phân tích
micro, không tải thêm model, và không thay pipeline âm thanh hội thoại.

Core vẫn sở hữu state machine và quyền sử dụng audio. `BootEvent`, hook `Board`
và hook `Display` là hợp đồng dùng chung; chuỗi thương hiệu, âm thanh, cấu hình
boot và cách trình bày do robot cung cấp. Module radio/notify generic không
phụ thuộc GPIO, QR, OLED hay lớp board cụ thể. Các file C/C++ của robot hiện
được giữ trực tiếp trong thư mục board để phù hợp cơ chế chọn source của CMake.

Firmware custom cung cap cac tool MCP de XiaoZhi co the thuc hien truc tiep cac lenh tu nhien:

- `self.robot.move`: di chuyen `forward`, `backward`, `left` hoac `right` theo thoi gian ngan.
- `self.robot.stop`: dung ngay ca hai motor va huy routine dang chay.
- `self.robot.be_lively` chay lap vo han chuoi tien/lui/quay trong task rieng cho den khi goi `self.robot.stop` hoac gui lenh di chuyen moi; `self.robot.dance` chay routine ngan co gioi han.
- `self.robot.set_emotion`: doi mat TFT sang cac emotion custom nhu `happy`, `sad`, `surprised`, `sleepy` hoac `confused`.
- `self.robot.set_oled_mode`: chon `clock`, `marquee`, `status` hoac `off` va luu mode vao NVS.
- `self.robot.set_oled_marquee_speed`: đặt tốc độ chữ chạy đã lưu theo cấp 1 chậm, 2 vừa, 3 nhanh, 4 rất nhanh, 5 cực nhanh; áp dụng ngay nếu OLED đang ở mode chữ chạy.
- `self.robot.show_ip` và `self.robot.get_status`: hiển thị IP local và kiểm tra Wi-Fi, IP, routine, kết nối WSS bridge tới MCP server cùng trạng thái microSD đã mount. `sd_card_mounted=true` nghĩa là thẻ SD sẵn sàng; board không có chân card-detect nên trạng thái chưa mount không xác nhận được thẻ vật lý có đang cắm hay không.
- `self.robot.show_oled_text`: hiện câu tùy chọn bằng marquee tạm thời trong 1–30 giây, không ghi đè nội dung đã lưu; hỗ trợ tham số `speed` cấp 1–5. Ví dụ: “Hiện trên OLED câu Xin chào với tốc độ chậm”.
- `self.robot.show_payment_qr`: hien ma QR tai khoan ngan hang tren TFT trong thoi gian tam thoi. Vi du: "Hien ma QR thanh toan".
- `self.network.ip2qrcode`: hiện QR mở webserver theo IP Wi-Fi hiện tại, không thay QR ngân hàng.
- `self.robot.show_qr`: hiện QR URL/text tạm thời, nhận `payload`, `caption` và `duration_ms`; không lưu. Yêu cầu thanh toán phải dùng `show_payment_qr`, không suy đoán tài khoản từ chatbot. Cấu hình QR ngân hàng chỉ đổi qua web của chủ robot.

Music va radio duoc MCP tach thanh hai flow: music dung `music_search`/`music_play`,
con radio dung `radio_search`/`radio_start`. Firmware khong chua provider, station ID
hay logic Zing; player chung nhan URL da duoc resolve qua `media.play` hoac `radio.start`.
Track co metadata va timed subtitles, co the stop bang `media.stop`; radio co API
`/api/radio/start|stop|status` va reconnect stream. Yeu cau media den luc robot ban
duoc giu mot slot toi khi conversation ve `idle`; lenh moi nhat thay the lenh dang cho.

Với nhạc online, MCP có thể gửi `media.queue` cho một playlist hoặc ca sĩ
phù hợp. Robot giữ tối đa 12 mục nhẹ, mở từng URL proxy khi đến lượt và tái
sử dụng player nhạc hiện có. Hết một bài hoặc gặp lỗi nguồn, robot thử bài kế
trong cùng chế độ phát. Chạm đơn chuyển bài, chạm đôi dừng cả danh sách và
quay lại `idle`. Yêu cầu phát một bài tiếp tục dùng `media.play`.

Khi nhận `radio.start`, firmware đọc metadata tên đài, tần số (nếu nguồn có),
thể loại, quốc gia, codec và bitrate từ lệnh device bridge. TFT hiện giao diện
Music khi xử lý chuyển sang trạng thái `radio`, không cần chờ frame âm thanh
đầu tiên. Metadata được áp dụng sau bước cập nhật status để callback đổi trạng
thái không xóa thông tin kênh vừa nhận; thông tin được giữ đến khi radio dừng.
Log `RobotDisplay: Radio TFT: station=... details=... visible=1` xác nhận metadata
đã được áp dụng và giao diện player đã được bật trong LVGL. Lệnh `radio.status`
qua device bridge trả metadata
đang phát. Radio Browser cung cấp metadata Internet Radio, không có tần số
FM/AM; bitrate và codec là thông số luồng mạng.

![Sơ đồ đăng ký MCP và luồng music/radio từ service đến firmware](docs/features/music-radio-mcp-flow.svg)

Trong production, `app.py` đăng ký tool music/radio bằng decorator FastMCP
`@mcp.tool`; `XiaoZhiMcpEndpoint.run_forever()` mở WebSocket outbound tới MCP
Access Point để đăng ký/chuyển tiếp MCP JSON-RPC vào `/mcp` trong cùng service.
Firmware không đăng ký lại các tool music/radio. Riêng tool điều khiển robot,
`Application::Initialize()` gọi `McpServer::AddCommonTools()` và
`AddUserOnlyTools()`; board gọi `RegisterRobotMcpTools()`, nơi thêm `self.robot.*`
qua `McpServer::AddTool()`. Các tool này đi theo XiaoZhi device protocol.
Robot mở TLS WSS outbound tới service để nhận lệnh playback, sau đó tải audio
riêng qua HTTP proxy. Sơ đồ chi tiết nằm tại
[`docs/features/music-radio-mcp-flow.svg`](docs/features/music-radio-mcp-flow.svg).

Production MCP điều khiển robot bằng một WebSocket TLS riêng do robot chủ động
mở tới VPS (`wss://robot.kynangso.com/device/bridge`); không dùng endpoint HTTP LAN,
reverse SSH tunnel hay WebSocket/MQTT hội thoại XiaoZhi. Bật
`XIAOZHI_MCP_DEVICE_WSS_ENABLE` và URI được cấu hình sẵn cho variant `kynangso-robot`;
firmware dùng chung không cần token lúc build và không tự tìm secret trong repo
bên cạnh. Cấp danh tính riêng cho từng robot qua mã enrollment HTTPS dùng một lần,
rồi gửi credential qua USB–UART bằng tiện ích PC:

Nhận dạng USB `INFO`/`PAIR` dùng ID phần cứng `kns-<MAC>`, độc lập với ID WSS cũ trong NVS. Task provisioning dùng stack RAM nội để tránh assert khi cache flash bị tắt. Cấu hình WSS hiện có chỉ đổi khi chủ động provision credential mới.

```powershell
python scripts/provision_robot_bridge.py --port COM6 --server https://robot.kynangso.com --uri wss://robot.kynangso.com/device/bridge
```

Thay COM bằng cấu hình thật. Robot lưu một blob JSON trong NVS `mcp_bridge`,
ưu tiên runtime trước cấu hình legacy. Chỉ khi chủ động đặt
`XIAOZHI_MCP_DEVICE_WSS_TOKEN_FILE` hoặc `XIAOZHI_MCP_DEVICE_WSS_TOKEN` mới nhúng
token legacy vào firmware. Không commit hoặc in token. Xem quy trình đầy đủ,
ACK/reboot, TLS, khôi phục và rủi ro trích xuất NVS tại
[`docs/features/device-bridge/README.md`](docs/features/device-bridge/README.md).
Client xác thực TLS bằng
CA bundle, reconnect sau mất mạng và ACK `queued` khi cùng dispatcher media/radio
đã nhận lệnh. `radio.status` trả state thật của player; ACK không khẳng định audio
đã phát thành công. Audio vẫn được tải riêng từ URL proxy do MCP gửi qua lệnh.
HTTP `/api/media/*` và `/api/radio/*` tiếp tục hữu ích cho test local cùng LAN.
Chi tiết cấu hình server và certificate nằm trong `xiaozhi-kynangso-services/docs/setup.md`.

Live TV dùng catalog SQLite lưu trên MCP server; truy cập **`/tv`** để tìm,
thêm/sửa/xóa kênh, kiểm tra URL HLS và phát/dừng trên robot. Trang giải trí dùng
card kênh, trạng thái phát thật và hỗ trợ tiếng Việt. Catalog không lưu NVS;
đổi container vẫn giữ danh sách qua Docker volume. Khi chat: `tv_search` tìm
tên/bí danh → `tv_play(channel_id)` → WSS `tv.start` → `RobotTvController` →
`RobotLiveTv`. `tv_status` đọc trạng thái thật, `tv_stop` hoặc **chạm đôi** dừng
cả hình/tiếng. Lúc bắt đầu TV, robot dừng nhạc SD/HTTP và hủy playlist SD đang
chờ; lệnh audio TV được thử lại sau khi worker cũ thoát. Nếu audio chưa khởi động
sau 15 giây, phiên TV dừng và báo lỗi thay vì giữ loading. Nút Stop tại web hoạt
động ngay cả khi VPS không kết nối.

Server chuyển HLS thành MJPEG 240×240/12 fps và Opus; audio dùng player chung,
không tạo pipeline riêng. Frame tối đa 128 KiB, một frame chờ mới nhất; worker
video/HTTP dùng stack PSRAM. Board N16R8 giữ RX 6/24, BA 6, TCP window 17.280
byte, 16 socket tổng và tối đa 4 kết nối web để dành chỗ cho WSS/audio/video.
Tên kênh ở góc trên phải TFT dùng font Unicode của theme. Báo thức/QR giữ ưu
tiên; ảnh hoặc nhạc/radio mới kết thúc quyền hiển thị TV tương ứng.

Khi nhạc SD được yêu cầu trong lúc TV chạy, firmware báo dừng worker TV và gỡ lớp hiển thị TV ngay; audio radio được hủy, còn nhạc SD chờ worker HTTP audio thoát trước khi phát. Timeout đọc audio hiện là 15 giây, nên lần chuyển này có thể chờ worker trả về từ lần đọc đang chạy.

Workflow kỹ thuật, đăng ký MCP, RPC hai chiều, API, vòng đời streaming và giới
hạn nằm tại [Live TV](docs/features/live-tv/README.md). Kế hoạch đã chốt và bằng
chứng triển khai nằm trong [PLAN.md](docs/features/live-tv/PLAN.md); đây là điểm
tiếp tục công việc khi đổi phiên. Chỉ dùng nguồn không DRM. Hai track hiện chưa
có PTS chung, do đó số fps không chứng minh độ đồng bộ môi chính xác.

Camera giao thông là luồng ảnh tĩnh riêng, không dùng audio hoặc decoder Live TV.
Khi MCP tìm theo địa chỉ, tên đường, giao lộ hoặc phường/xã, một kết quả sẽ mở
ảnh trực tiếp; nhiều kết quả hiện danh sách trên TFT trong 7 giây: chạm đơn để
chuyển, chạm đôi để chọn, giữ để hủy. Ảnh được giới hạn 240×240/120 KiB và tải
theo chu kỳ 3–30 giây; TFT hiện tên/vị trí, OLED phụ hiện tên camera, địa điểm,
chu kỳ và chất lượng trong 15 giây rồi trở về nội dung cũ. Chạm đôi hoặc gọi
wakeword để vào hội thoại sẽ dừng camera. Xem [workflow camera giao thông](docs/features/traffic-camera/README.md)
và [kế hoạch nghiệm thu cùng phần mở rộng MCP](docs/features/traffic-camera/PLAN.md).

Dashboard web co them nut `Hieu dong`, `Dancing` va `Dung`. Routine chay trong task rieng, tu dong dung sau khi hoan thanh, bi huy boi Stop, hoac bi thay the boi lenh di chuyen thu cong. Hay nang robot khoi mat dat khi test.

Mode status cua OLED hien ngay theo dang `dd-MMM` (vi du `14-Oct`) thay cho `dd/mm/yy`.

> Bitmap 1-bit 37x37 gốc trong `features/payment/payment_qr_bitmap.h` (185 byte) vẫn là mặc định
> dự phòng khi chưa cấu hình QR mới. QR động dùng bộ mã hóa Nayuki có sẵn
> trong LVGL, bật bằng `CONFIG_LV_USE_QRCODE=y` ở variant board. Ma trận tối đa
> 65x65 chiếm khoảng 0,6 KiB, buffer mã hóa tạm khoảng 1 KiB; không tạo canvas
> RGB565 240x240 (~112 KiB). Renderer vẽ đen/trắng, scale nguyên ít nhất 2 px/module,
> quiet zone 4 module và caption tùy chọn nằm ngoài vùng QR. Hết hạn sẽ về
> đúng boot/nhạc/mắt hiện tại, không nhất thiết luôn về mắt.

Dashboard có mục "QR thanh toán & chia sẻ": dán **nội dung gốc đọc từ QR**
(ví dụ chuỗi VietQR/EMV hoặc URL), nhập caption rồi xem thử và quét kiểm tra
người nhận/số tiền trước khi lưu làm mặc định. Đây không phải upload ảnh PNG,
không nhận link ảnh để tự tải/giải mã, không tự sửa checksum/tài khoản/số tiền.
Xóa payload và lưu để trở lại bitmap cũ. QR tạm hoặc QR IP không ghi đè QR đã lưu.
Không đưa dữ liệu QR ngân hàng vào log. Test host nằm ở `tests/qr_code_test.cc`;
còn cần quét trên TFT thật, thử xoay màn hình, reboot, renew timeout và QR
hết hạn trong lúc nhạc/boot vẫn chạy.

Đối chiếu `develop_vn`: module `features/QRCode` tạo QR từ text/URL và tool
`self.network.ip2qrcode` hiện URL IP; checkout tham khảo chưa có cấu hình
ngân hàng trong module này. Mượn khả năng QR động và caption, nhưng giữ
renderer gọn/overlay priority/thời gian quét của robot thay vì nhập canvas
RGB565 toàn màn hình, singleton và static callback context của họ.

## KINH NGHIỆM CHO LẮP RẮP LINH KIỆN:
- OLED phụ: SDA GPIO1, SCL GPIO2 theo sơ đồ ngày 15/11/2026.
- Bluetooth D1 trên board đang lắp: rail 3,3 V S3 → pad VCC, GND chung; pad 3V3 của board này không phù hợp trong cách đấu đã thử. Đây là ghi nhận riêng cho board này, không áp dụng mặc định cho mọi bản clone. Ngắt rail từ S3 khi cấp USB-C cho D1.
- LED Edison nối nhánh GPIO19 trong sơ đồ, chưa được firmware khởi tạo/điều khiển. Với LED công suất cần driver phù hợp, không lấy dòng tải trực tiếp từ GPIO; GPIO19 không còn dành cho native USB.
