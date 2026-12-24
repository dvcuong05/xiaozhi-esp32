# Feature plan — KyNangSo Robot

Cập nhật lần cuối: 12/12/2026. Tài liệu này là mục lục trạng thái và đề xuất
tính năng cho firmware custom `kynangso-robot`. Luồng kỹ thuật chi tiết nằm
trong các tài liệu được liên kết và [README phần cứng](../readme.md).

> **Cách đọc nhanh**
>
> ✅ Tính năng đã triển khai được tổng hợp ở cuối tài liệu.
>
> 🧪 Các mục đầu tài liệu là phần còn chờ nghiệm thu trên robot thật.
>
> 💡 Backlog là ý tưởng đề xuất, chưa phải cam kết triển khai.

## 🏷️ Quy ước trạng thái

- ✅ **Hoàn thành**: phần mã nguồn và tích hợp đã có; bằng chứng build, triển khai
  hoặc kiểm tra robot được ghi riêng, không suy ra từ dấu `[x]`.
- 🧪 **Nghiệm thu còn mở**: implementation đã có nhưng còn bước xác nhận trên
  phần cứng/bản firmware hiện tại.
- 💡 **Backlog đề xuất**: chưa chốt phạm vi hoặc điều kiện tiên quyết; chưa phải
  cam kết triển khai.
- ⏸️ **Tạm hoãn**: giữ quyết định hiện tại, không tính là việc đang làm.

## 🧪 Nghiệm thu còn mở

Các mục dưới đây không phải feature thiếu mã nguồn. Chúng cần thiết bị thật,
thẻ nhớ hoặc nhiều robot để xác nhận hành vi cuối cùng.

- [ ] **Theme tùy chỉnh V2 và GIF**: sau khi nạp firmware hiện tại, thử lưu,
  preview và khôi phục theme hình học; thử trường hợp không có microSD và có
  microSD; kiểm tra mapping đủ 21 biểu cảm, GIF lỗi/thiếu, chuyển biểu cảm khi
  phát nhạc SD và mức dùng PSRAM. Người dùng đã xác nhận GIF Cherry PoC chạy
  mượt; kết quả đó chưa thay cho kiểm tra editor V2 trên bản hiện tại.
- [ ] **microSD trên cấu hình đang dùng**: thử khởi động lại nhiều lần, thao tác
  đọc/ghi, phát MP3, mở album ảnh và GIF; thử thiếu thẻ, lỗi mount, kết nối lại
  và tháo an toàn. Đối chiếu sơ đồ với pin map hiện hành trong README; không
  tháo thẻ khi đang I/O.
- [ ] **Lịch và âm thanh nhắc**: kiểm tra nhắc lặp qua các ngày, chờ đồng bộ NTP,
  chuông khi robot đang phát media/nghe/nói, âm thanh fallback khi không có SD,
  và chạm xác nhận/snooze. Countdown/Pomodoro dùng thời gian đơn điệu và không
  khôi phục sau reboot theo quyết định hiện tại.
- [ ] **Kể chuyện trên TFT/OLED**: nạp build N16R8, xác nhận thẻ tiêu đề/thể
  loại và trạng thái kể/nghe, chạm đôi để ngắt, gọi `storytelling(action="stop")`,
  rồi kiểm tra màn hình trở về giao diện thường. “Kể tiếp” lấy truyện mới, không
  resume đúng giữa câu. [Workflow](features/storytelling/README.md).
- [ ] **Nhật ký offline**: bật/tắt chủ động, xác nhận mặc định tắt, kiểm tra file
  `/robot/logs/system.jsonl`, xoay vòng/giới hạn dung lượng và bảo đảm không có
  log được gửi qua mạng. [Workflow](features/diagnostics/README.md).
- [ ] **Smoke test sau các thay đổi gần đây**: xác nhận OLED theo pin SDA1/SCL2,
  TFT đúng chiều, motor/Stop, mic/loa, touch, Wi-Fi reconnect, QR và chuyển giao
  diện giữa mắt robot, nhạc/radio, TV và lịch.

> [!NOTE]
> Chủ robot xác nhận các luồng camera ngoài Vision hoạt động và cấu hình chu kỳ
> mặc định 3 giây đã được kiểm tra. Vision vẫn tắt theo quyết định hiện tại.
> Xem [roadmap backend](../../../../../../../xiaozhi-kynangso-services/docs/ROADMAP.md).

### 📺 Live TV — nghiệm thu mở rộng tùy chọn

Chủ robot đã xác nhận TV chạy liên tục hơn 25 phút với hình và tiếng ổn; đây là
mốc nghiệm thu thực tế đã đạt. Nếu cần tăng độ tin cậy trước khi mở rộng nguồn
kênh hoặc số robot, có thể chạy thêm soak test 30–60 phút và đo RAM/FPS/WSS,
đứt mạng, cùng độ lệch A/V. Đây là kiểm tra tăng cường, không phải điều kiện để
coi feature đã triển khai.

Chi tiết và bằng chứng: [kế hoạch Live TV](features/live-tv/PLAN.md) và
[workflow firmware](features/live-tv/README.md).

## Tiến độ gần nhất

| Mốc | Trạng thái | Phạm vi |
| --- | --- | --- |
| Phân tách service/domain | Chủ dự án xác nhận toàn bộ phase và kiểm thử robot thật đạt | Admin dùng quantri.kynangso.com; firmware kết nối API/WSS trên robot.kynangso.com qua cổng 443. Trình nạp USB/Web Serial và các tính năng trong phạm vi phase chạy ổn định. |
| Hôm nay của tôi | Chủ robot xác nhận hoạt động như mô tả (13/12/2026) | Nút `/time` và câu thoại hiển thị lịch, thời tiết và mốc chuẩn bị; lịch giải trí/xổ số không lẫn vào lịch cá nhân. |
| [Màn hình chờ động](features/info-shuttle/README.md) | Luân phiên TFT và theme `.packl` đã triển khai, chờ build N16R8 và xác nhận trên robot | Nhiều theme trong `/robot/wait-screens/`; người dùng chọn pack trong Dashboard. Pack tùy biến thẻ Thời tiết, các thẻ khuôn mặt/lịch và quyền ưu tiên TFT vẫn giữ nguyên. |
| [Lịch cá nhân, giải trí và xổ số](features/time/README.md) | Radio/TV và lịch xổ số sau sửa retry đã được chủ robot xác nhận hoạt động (13/12/2026) | `/time` quản lý lịch dịch vụ riêng. Xổ số lặp theo thứ/giờ, retry tối đa 3 lần cách nhau 10 phút khi chưa có kết quả. |
| [Xưởng kịch bản robot](features/script-studio/README.md) | Chủ robot xác nhận hoàn tất (13/12/2026) | Khối di chuyển tối đa 30 giây, ghép biểu cảm, đèn và chờ. |
| [Thông báo tiền vào SePay](features/sepay/README.md) | V1 đã thử trên robot · V1.1 chờ kiểm tra TFT và loa | Lọc theo tiền, từ khóa và giờ. Thẻ ví nhận tiền, chuông hoặc giọng Việt tùy chọn trên microSD, hỗ trợ ẩn số tiền. |
| [Ghi nhớ tiến độ](features/focus-progress/README.md) | Chủ robot xác nhận hoạt động như mô tả (13/12/2026) | Một dự án đang theo dõi, gồm phần đã làm và bước kế tiếp. Xem/cập nhật ở `/time` hoặc hỏi bằng giọng nói. |
| [Kết quả xổ số và dò vé](features/lottery/README.md) | Luồng hiển thị đã nghiệm thu trước đây; hỗ trợ dự báo theo từng đài/miền mới nối ở Backend MCP, chưa nghiệm thu lại trên robot vật lý | MCP gọi Lottery API nội bộ qua service token; XSKT gửi `display.lottery_tables` gồm tên từng đài và số. Vietlott gửi sáu bóng qua `display.lottery_draw`. Firmware không chứa khóa API, không polling hoặc lưu số/vé. |
| [Bóng đá và Sport](../../../../../../../xiaozhi-kynangso-services/docs/features/football/README.md) | Chủ robot xác nhận kiểm thử đầy đủ hoạt động tốt (12/12/2026) | Kết quả, BXH, lịch thi đấu; TFT tối ưu riêng từng bố cục, tên đội một dòng có dấu ba chấm, cuộn liên tục. |
| [Camera giao thông](features/traffic-camera/README.md) | Các luồng ngoài Vision đã được chủ robot xác nhận; nghiệm thu camera khép lại | Vision vẫn tắt theo quyết định. Xác nhận tải lại trang admin để kiểm tra cấu hình mặc định 3 giây là đầu việc riêng phía backend. |
| [MCP đọc hiểu văn hóa](features/cultural-readings/README.md) | Thần số học và Bát Trạch V1.1 đã được chủ robot nghiệm thu (13/12/2026) | `cultural_reading` định tuyến theo câu thoại. Bát Trạch dùng năm Lập Xuân và lời luận theo bối cảnh; TFT dùng chung thẻ 30 giây, continuous scroll. Bói bài/Tarot/tử vi tổng quát là nhánh tương lai. |
| [Kể chuyện tiếu lâm](features/storytelling/README.md) | TFT/OLED, trạng thái kể/nghe và chạm đôi đã được nối; chờ build và nghiệm thu robot thật | Gateway chọn truyện; firmware chỉ nhận metadata. Chạm đôi ngắt lời kể; MCP stop đóng thẻ; “kể tiếp” lấy mẩu mới. Không hỗ trợ resume chính xác giữa câu. |
| iOS giai đoạn 2 | Mốc tiếp theo | App dò robot qua Bonjour, mở dashboard và thiết lập Wi-Fi qua BLE. Cần nghiệm thu trên iPhone thật. |
| Kịp giờ | Tạm dừng phát triển | Tính ngược giờ chuẩn bị và giờ xuất phát đã có. Chưa mở rộng thêm theo ưu tiên hiện tại. |
| Máy chủ thoại tự host | Đã có kế hoạch chi tiết, chờ thảo luận | Dựng staging song song, kiểm tra WSS/OTA và luồng MCP; chưa chuyển robot production. |

### Kịp giờ · Lập kế hoạch ngược

**Ví dụ:** “Thứ Hai tôi cần có mặt lúc 8:00, đi đường 25 phút, chuẩn bị
15 phút và chừa 10 phút.” Robot đề xuất **7:10 bắt đầu chuẩn bị**,
**7:25 xuất phát** và **8:00 có mặt**, theo giờ Việt Nam.

- **Trước khi lưu:** hiển thị ba mốc trên TFT và `/time`. Nếu thiếu ngày,
  giờ hoặc thời lượng, hỏi đúng thông tin còn thiếu. Nếu đã muộn, báo còn bao
  nhiêu phút và mốc nào đã qua. Người dùng xác nhận rồi robot mới lưu.
- **Khi đến giờ:** dùng chuông nhắc hiện có và hiển thị mốc đang đến hạn.
  Có thể xác nhận đã chuẩn bị xong hoặc đã xuất phát trên web. Đổi giờ đích
  sẽ tính lại các mốc tương lai và hiển thị trước khi áp dụng.
- **Bản đầu:** một kế hoạch đang hoạt động, chạy offline, thời lượng do người
  dùng nhập, dùng chung bộ lập lịch. Lưu và sửa các mốc theo nhóm để tránh
  sót nhắc cũ; nếu thiếu chỗ lưu, báo lỗi trước khi ghi bất kỳ mốc nào.
- **Nghiệm thu:** kiểm tra kế hoạch qua nửa đêm, mốc đã qua, NVS đầy, đổi giờ
  và khởi động lại. Thử trên TFT khi robot đang phát nội dung để xác nhận
  thông báo đến hạn xử lý theo đúng ưu tiên của bộ lập lịch.

## 💡 Backlog đề xuất — chưa chốt triển khai

Thứ tự dưới đây là gợi ý theo mức phụ thuộc, không phải cam kết hay thứ tự bắt
buộc. Trước khi chọn một mục, cần chốt hành vi người dùng, nguồn dữ liệu/phần
cứng, giới hạn tài nguyên và phần nào thuộc MCP server.

### ☁️ Hạ tầng hội thoại

- [ ] **Máy chủ thoại KyNangSo tự host**: đánh giá `xinnan-tech/xiaozhi-esp32-server`
  làm nền tảng ứng viên; dựng staging tách biệt, trước mắt dùng API cho ASR/LLM/TTS,
  kết nối lại các MCP và Device Bridge KyNangSo, rồi chuyển một robot canary trước.
  Giới hạn tool phải được đo ở server/model đang chọn; ưu tiên lọc tool theo miền
  chức năng thay vì giả định mọi backend đều có cùng trần 32. Chưa đổi endpoint
  production hay firmware phát hành. [Kế hoạch chi tiết](features/self-hosted-xiaozhi/PLAN.md).

### 📡 Dịch vụ và dữ liệu

- [ ] **Nhà thông minh**: xác định thiết bị và API cần điều khiển trước. Với
  SmartThings, ghép TV/tài khoản và xác nhận quyền API; backend giữ credential,
  firmware chỉ gửi yêu cầu MCP. IR là đường điều khiển riêng, không giả định
  thay thế hoàn toàn SmartThings.
- [ ] **Gói dịch vụ và thanh toán**: trước tiên xác định gói, quyền lợi, chủ thể
  sở hữu robot và quy tắc gia hạn/thu hồi. Sau đó thiết kế entitlement giữa
  `myrobot.kynangso.com`, MCP server và firmware; chưa thêm cơ chế thanh toán
  hoặc khóa tính năng phía robot khi nghiệp vụ chưa chốt.

### 💬 Trải nghiệm hội thoại

- [ ] **Học nhanh cùng robot** *(TFT toàn màn hình, điểm trên OLED, chạm đôi hoặc kết thúc hội thoại để thoát. Chờ thử lại trên robot)*:
  phiên hỏi đáp bằng giọng nói theo chủ đề và mức độ người học chọn; hỏi từng
  câu, chờ trả lời, cho gợi ý/bỏ qua, chấm trong phiên và điều chỉnh độ khó.
  Điểm do LLM chấm, không phải đánh giá chuẩn hóa; trạng thái chỉ ở RAM. Đã
  gộp ba thao tác OLED để giữ tool inventory dưới trần 32. Build ESP32-S3
  với ESP-IDF 6.1.1 và `vi-VN` đã thành công; còn cần flash và kiểm tra WSS/MCP,
  ngắt lời, nghe/nói liên tục, sai/mơ hồ cùng các điều kiện nghiệm thu trên
  robot thật. [Kế hoạch](features/quick-learning/PLAN.md).
- [ ] **Gia sư học tập**: mở rộng Học nhanh cùng robot sang Toán, Lý, Hóa, Văn,
  Sinh, Sử Việt Nam và thế giới; chốt giải thích theo độ tuổi và cách tra cứu
  cho nội dung cần cập nhật.
- [ ] **Gia sư ngôn ngữ**: Anh, Pháp, Trung, Hàn, Nhật, Thái, Nga và Việt; chốt
  các chế độ luyện nói, sửa câu và bài tập thay vì chỉ liệt kê ngôn ngữ.
- [ ] **Kể chuyện và hài hước cho trẻ**: xác định nhóm tuổi, độ dài, giọng đọc,
  nội dung phù hợp và cách dừng/phát tiếp.
- [ ] **Mở rộng phản hồi chạm**: âm báo theo biểu cảm từ microSD đã có. Chuyển động bánh xe theo
  chạm vẫn phải tùy chọn, mặc định tắt và chỉ mở sau khi xác nhận điều kiện an
  toàn cũng như không làm gián đoạn audio/hội thoại.
- [ ] **Nhắc lịch âm**: tra cứu sự kiện âm lịch theo ngày đã có qua MCP và TFT;
  trước khi thêm nhắc lặp âm lịch, chốt quy tắc năm nhuận, ngày 30 không tồn
  tại, nguồn dữ liệu và hành vi khi server mất kết nối.
- [ ] **Mở rộng nội dung giải trí**: Tarot/tử vi tổng quát là ý tưởng riêng,
  chưa thuộc V1 thần số học; cần xác định rõ dữ liệu đầu vào và tránh trình bày
  suy đoán như thông tin chắc chắn.

### 🛠️ Phần cứng và tích hợp tại nhà

Các mục này giữ những tích hợp cần xác nhận phần cứng hoặc hoàn thiện ở giai
đoạn sau; implementation đã có được ghi ở phần **Hoàn thành**.

- [ ] **VL53L0X và điều hướng an toàn · nghiệm thu phần cứng**: firmware đã có
  đo khoảng cách, interlock fail-closed, chọn hướng vật cản/mặt bàn và hiệu chuẩn.
  Cần kiểm tra trên board thật sau build: I²C SDA42/SCL41, độ ổn định số đo,
  dừng bánh khi có vật cản hoặc mất mẫu, rồi mới thử mép bàn với robot được giữ
  an toàn. Cảnh báo dừng đã phủ lý do lên OLED (icon nhấp nháy, tự phục hồi nền)
  và nháy Edison 3 giây nếu đèn đã bật; xác nhận phần cứng còn chờ board. Một
  cảm biến chỉ giám sát được hướng nó đang chĩa tới.
- [ ] **Đèn Edison · nghiệm thu và mở rộng**: firmware đã có [hiệu ứng hai đèn](features/edison-led/README.md) cho trạng thái, cảm xúc, chạm, rẽ joystick, dừng và nhịp tự khám phá (tiến/lùi/rẽ). Kiểm tra trên robot thật; có thể bổ sung cảnh báo pin yếu khi có dữ liệu cảm biến tương ứng. Đo dòng và nhiệt trước khi thử hiệu ứng theo nhạc.
- [ ] **Điều khiển hồng ngoại**: xác nhận module phát; nếu cần học remote thì
  chọn thêm module thu. Bắt đầu với tập lệnh và model TV/điều hòa cụ thể.
- [ ] **Camera IP gia đình**: use case riêng với camera giao thông; cần thiết bị,
  quyền truy cập, codec/độ phân giải và đánh giá truy cập an toàn từ LAN. Không
  mặc định Live TV HLS hỗ trợ được mọi camera.
- [ ] **Loa Bluetooth**: chỉ làm prototype khi có nhu cầu rõ; chọn phần cứng
  co-processor, đường PCM, độ trễ, audio focus và reconnect trước.
- [ ] **Hồ sơ/tài nguyên robot trên SD**: chỉ mở rộng khi có cấu hình cụ thể cần
  chia sẻ giữa các máy; schema phải validate và có fallback. Không lưu Wi-Fi,
  token hoặc bí mật dạng rõ trên thẻ.

## ⏸️ Tạm hoãn và quyết định đã chốt

- Tạm dừng phát triển thêm Kịp giờ theo ưu tiên mới. Giữ hành vi hiện có và
  không mở rộng cho đến khi được ưu tiên lại.
- Tạm hoãn pause nhạc/radio bằng TTP223. Chạm đôi hiện dừng playback và đưa
  robot về `idle`; chạm đơn chuyển bài chỉ áp dụng trong playlist album/ca sĩ
  từ SD.
- Countdown/Pomodoro không cần khôi phục sau reboot; tiếp tục dùng bộ đếm đơn
  điệu khi robot đang chạy.
- Laser chưa đưa vào roadmap triển khai. Nếu có nhu cầu tương tác sau này, ưu
  tiên LED chỉ điểm an toàn và rà soát phần cứng trước.

## ✅ Hoàn thành

- **Kết quả, lịch thi đấu và bảng xếp hạng bóng đá** — WSS `display.football_bulletin`
  dùng cùng view TFT và bộ cuộn liên tục của bản tin giá; tối đa 20 dòng, giữ 30 giây
  foreground rồi trả UI về trạng thái trước. Bố cục BXH/kết quả/lịch dùng nền tím
  thể thao; tên đội luôn một dòng và rút gọn bằng dấu ba chấm. BXH canh cột P/PTS;
  kết quả nêu số vòng và không tô hồng riêng đội thắng; lịch ghi ngày/vòng ở header,
  mỗi hàng chỉ có giờ đấu ở giữa với màu ngày tương ứng. Firmware không tải logo hay truy cập
  mạng ngoài. Backend giữ dữ liệu/logo trong DB bóng đá riêng để dùng tiếp cho
  `sport.kynangso.com`. Chủ robot xác nhận kiểm thử toàn bộ tính năng hoạt động tốt
  ngày 12/12/2026. Chi tiết backend ở
  [tài liệu bóng đá](../../../../../../../xiaozhi-kynangso-services/docs/features/football/README.md).
- **Camera giao thông** — MCP tìm/chọn camera, WSS cấp ảnh và TFT/OLED hiển thị.
  Chủ robot xác nhận các luồng ngoài Vision hoạt động tốt và khép nghiệm thu;
  Vision hiện tắt ở production. Cấu hình mặc định 3 giây trên trang admin đang
  chờ xác nhận sau khi tải lại trang, theo dõi tại roadmap backend.

Các mục đã rời backlog implementation. Trạng thái kiểm chứng cụ thể được ghi
trong feature doc hoặc README; dấu hoàn thành không có nghĩa mọi tổ hợp phần
cứng/nguồn dữ liệu đều đã được kiểm thử.

### 🧩 Nền tảng và vận hành

- **Dashboard qua địa chỉ nội bộ** — tên `.local` riêng theo robot,
  nhận diện qua `/api/status` và bố cục Dashboard cho điện thoại.
  [Cách mở từ iPhone](../readme.md#mở-dashboard-từ-iphone)
- **Firmware và dashboard** — source được chia theo board/core/feature/display/
  integration/web; HTTP và MCP dùng chung controller; dashboard điều khiển
  motor, routine và thiết lập robot. [README board](../readme.md)
- **Flash 16 MiB** — partition riêng cho N16R8, NVS mở rộng, hai OTA slot và
  vùng assets. [Cấu hình board](../readme.md)
- **Device Bridge và OTA** — token riêng mỗi robot, enrollment/provision USB,
  registry nhiều thiết bị; cập nhật firmware có kiểm tra tương thích, SHA-256
  và rollback của bootloader. [Device Bridge](features/device-bridge/README.md) ·
  [OTA](features/firmware-ota/README.md)

### 🤖 Chuyển động và cảm biến

- **VL53L0X và Tự khám phá** — task cảm biến riêng, lọc số đo, cấu hình lưu NVS,
  interlock dùng chung cho lái tay/joystick/routine và truy vấn qua
  `self.robot.get_status`. Cùng MCP hiện có, `self.robot.be_lively` hỗ trợ
  `mode=distance_safety` với action bật/tắt, chọn hướng trước/mép bàn và hiệu
  chuẩn; `mode=explore` chỉ chạy khi bảo vệ bật, số đo mới và (ở chế độ mép bàn)
  đã hiệu chuẩn. Tự khám phá dùng PWM 85%; người dùng có thể tinh chỉnh trên
  webserver quãng lùi (mặc định 180–300 mm), thời gian xác nhận mặt bàn, góc
  xoay (mặc định 240°), tốc độ bánh đã đo và khoảng cách tâm bánh để ước tính
  thời lượng chuyển động. Xoay tại chỗ, tăng góc 20° mỗi lần gặp mép lặp lại
  đến tối đa 300°; timeout cảm biến được thử lại chậm và log có giới hạn tần suất.
  Double-tap khi routine/kịch bản/cảnh báo an toàn còn
  hoạt động sẽ dừng chuyển động, khôi phục OLED, rồi mở listening theo luồng chat
  sẵn có; double-tap lặp trong lúc dừng được bỏ qua. Interlock vẫn bật.
  Biểu cảm mắt tò mò phản ứng theo số đo vật cản/mép; cần xác nhận chuyển động
  thực tế trên robot, nhất là khi quay sau lùi mép vì cảm biến đơn không giám sát
  mép bên/hậu.
  [Cấu hình và giới hạn](features/distance-safety/README.md)

### 🎨 Màn hình và biểu cảm

- **TFT/OLED** — cấu hình qua web/MCP, font tiếng Việt cho OLED chạy chữ, màn
  hình thông tin động, QR và điều phối quyền hiển thị. [README board](../readme.md) ·
  [Màn hình thông tin](features/info-shuttle/README.md)
- **Theme robot** — 21 biểu cảm; theme LVGL dựng sẵn; editor JSON màu/hình học;
  upload nhiều GIF, mapping 21 trạng thái, preview trong trình duyệt và chỉ nạp
  GIF cần dùng từ SD. [Workflow và giới hạn](features/face-themes/README.md)

### 🎵 Âm thanh và nội dung microSD

- **Nhạc/radio** — Zing MP3 chạy trong MCP server, radio là provider riêng;
  player chung hỗ trợ metadata/lyrics; TFT có radio status, spectrum cho nhạc/
  radio và khẩu hình khi robot nói. [Sơ đồ MCP music/radio](features/music-radio-mcp-flow.svg)
- **microSD** — quản lý file/thư mục, phát MP3/Ogg/Opus, tìm và chuyển bài trong
  playlist SD, xem JPEG/album, chuông lịch có fallback khi thiếu thẻ; nhật ký
  offline chỉ lưu khi người dùng bật. [README board](../readme.md) ·
  [Nhật ký offline](features/diagnostics/README.md)
- **Âm báo chạm theo biểu cảm** — 21 ô MP3 trong `/robot/sounds/touch`,
  upload nhiều file và sửa mapping qua dashboard; có âm mặc định khi thiếu file.
  Đã triển khai; nghe thử trên test board còn chờ loa. [Cách cài âm báo](../readme.md#âm-báo-chạm-tùy-chọn)
- **TTP223** — chạm đơn chọn biểu cảm hoặc chuyển bài trong playlist SD; chạm
  đôi điều khiển hội thoại/dừng media; nhấn giữ dừng motor. Pause media chưa hỗ
  trợ. [README board](../readme.md)

### ⏰ Tiện ích và giải trí

- **Hẹn giờ nhanh trên dashboard** — đếm ngược 3/5/10 phút, tập trung 25 phút
  và chọn nhắc lại sau 5/10/15 phút.
- **Lịch cá nhân** — báo thức, nhắc việc lặp, countdown, Pomodoro; trang `/time`,
  API/MCP và UI TFT theo từng mode. [README board](../readme.md)
- **Ngày âm lịch và sự kiện V1** — hiển thị ngày âm Việt Nam trên `/time` và MCP
  `self.calendar.lunar` hỗ trợ ngày âm hôm nay, đổi dương → âm, âm → dương
  offline theo UTC+7; phát hiện tháng nhuận để hỏi lại thay vì đoán. Không cần
  worker hoặc dữ liệu lưu trên robot. MCP server `lunar_calendar_events` lấy
  sự kiện tháng từ Nhật Nguyệt, cache có giới hạn và gửi tối đa ba tiêu đề qua
  Device Bridge; robot tính ngày âm offline rồi vẽ tờ lịch màu trên TFT trong
  5 giây. Form nhắc việc vẫn hiển thị ngày âm ngay dưới trường chọn ngày. Nhắc
  việc lặp theo ngày âm còn nằm trong kế hoạch. Trang `/time` có thể đổi ngày âm
  sang ngày dương và điền vào form nhắc việc một lần. [Workflow và giới hạn](../readme.md).
- **Thời tiết và Random Wheel** — Open-Meteo qua MCP/WSS, làm mới theo yêu cầu;
  vòng quay 2–16 lựa chọn, tiếng Việt/English, giữ nhãn và hiệu ứng pháo giấy.
  [Màn hình thông tin](features/info-shuttle/README.md) ·
  [Random Wheel](features/name-wheel/README.md)
- **Live TV** — catalog kênh phía MCP, trang `/tv`, MCP search/play/status/stop;
  video MJPEG và audio Opus với giới hạn tài nguyên, tên kênh tiếng Việt trên
  TFT. Chủ robot xác nhận hình/tiếng ổn và chạy liên tục hơn 25 phút.
  [Workflow](features/live-tv/README.md) ·
  [Kết quả kiểm chứng](features/live-tv/PLAN.md)
- **Camera giao thông** — MCP search/play/status/stop, WSS cấp capability ảnh,
  chọn tối đa 10 camera trên TFT, OLED hiển thị metadata tạm thời và chạm đôi/
  wakeword để dừng. Chủ robot xác nhận các chức năng ngoài Vision hoạt động tốt;
  phân tích ảnh đã tích hợp nhưng tạm tắt phía backend, còn camera dọc tuyến là
  ý tưởng riêng. [Workflow](features/traffic-camera/README.md) ·
  [Checklist và kế hoạch](features/traffic-camera/PLAN.md)

### 📡 Dịch vụ và dữ liệu

- **Tin tức và dữ liệu thị trường Việt Nam**: MCP `news_headlines` truy vấn bản tin; MCP
  `market_data` đọc báo giá đã crawl trong SQLite cho nông sản, vàng, xăng dầu và ngoại tệ.
  TFT nhận payload có cấu trúc: một tile theo nhóm hoặc đủ bốn tile theo thứ tự nông sản →
  vàng → xăng dầu → ngoại tệ. Mỗi tile hiện 7 giây, tự cuộn danh sách dài và chỉ kết thúc
  sau tile cuối. Dữ liệu thiếu/cũ được ghi rõ; robot không gọi website nguồn. Cổ phiếu vẫn
  là feature riêng. Xem [workflow bản tin thị trường trên TFT](features/market-data/README.md)
  và [workflow tin tức](features/news/README.md).
  Người dùng xác nhận trải nghiệm bảng giá đạt mức sử dụng hiện tại.

### 📚 Tài liệu tham khảo

- [Sơ đồ mạch hiện hành (PNG)](circuit_diagram.png) · [SVG](circuit_diagram.svg).
- [Tổ chức module và luồng MCP](../readme.md).
- Kế hoạch backend đi kèm nằm trong repo `xiaozhi-kynangso-services`; trạng
  thái deploy/backend cần được xác nhận tại tài liệu của repo đó, không suy ra
  từ việc firmware đã build.
