# Theme khuôn mặt robot

Kho theme cho renderer LVGL của KyNangSo. Các theme thủ tục dùng cùng bộ biểu cảm, chuyển động mắt và miệng TTS. Ngoài theme vẽ sẵn, người dùng có thể tạo theme GIF nhiều biểu cảm trực tiếp từ Dashboard; toàn bộ GIF nằm trên microSD và chỉ được nạp khi cần.

Các trang theme và video đã cung cấp được dùng làm nguồn cảm hứng về cảm giác thị giác, cách trình bày và nhịp chuyển động. Không sao chép mã nguồn, firmware, ảnh GIF hay gói theme của bên khác. Hình ảnh mới được dựng bằng primitive LVGL của firmware.

## Theme tích hợp

- **Classic Cyan** — giao diện cyan gọn, nền đen.
- **Candy Rose** — mắt hồng bo mềm, nền tím đậm.
- **Neon Violet** — mắt tím và điểm nhấn mint.
- **Pixel Mint** — mắt kép với các ô mint lớn, tách khe và đổ độ sáng theo từng ô. Mắt khép khi chớp vẫn giữ hình dáng theo biểu cảm.
- **Aether Hologram** — mắt như tấm kính phát sáng, có lớp đùn, HUD và vệt quét.
- **Quantum Orbit** — vòng quỹ đạo đứt đoạn xoay quanh mắt với các điểm sáng di chuyển.
- **Prism Reactor** — mắt nhiều lớp như khối năng lượng, lõi giữa nhịp sáng và hạt plasma chuyển động.

## Theme tải thêm

Kho theme công khai: https://myrobot.kynangso.com/my/themes. Bốn gói đầu tiên gồm Red Devil, Capybara thư thái, Shiba vàng và Mochi Heart. Đây là gói JSON nhỏ, lưu màu và một kiểu vẽ đã có trong firmware; không mang ảnh, GIF, mã thực thi hay thư viện mới.

Để cài, tải gói JSON, mở **Dashboard → Biểu cảm robot → Kho theme khuôn mặt → Theme đã cài → Nhập file JSON**. Firmware tự lưu file tại `/robot/themes/<id>.json`; sau đó chọn **Tải lại danh sách** và bấm **Chọn theme**. Có thể chép file vào thư mục đó bằng trang microSD thay cho nút nhập. Tối đa 16 theme tùy chỉnh được lưu trên robot; các gói khác vẫn có thể tải từ kho MyRobot khi cần.

Các gói Red Devil, Capybara, Shiba và Mochi cần firmware có renderer tương ứng. Sau khi cài firmware hỗ trợ các style này, có thể tải thêm gói JSON cùng style mà không cần nạp lại firmware.

Các hiệu ứng tạo chiều sâu 2.5D bằng lớp sáng/tối, viền và opacity; firmware không chạy bộ dựng hình 3D thật.

## Sử dụng

Mở Dashboard → **Biểu cảm robot → Kho theme khuôn mặt**, rồi chọn **Dùng theme**. Theme đổi ngay khi robot đang ở giao diện mặt; TV, nhạc, QR và các màn hình ưu tiên vẫn giữ nguyên luồng hiển thị.

Có thể hỏi robot:

- “Đổi mặt robot sang Aether Hologram.”
- “Cho robot dùng Quantum Orbit.”
- “Chuyển sang Prism Reactor.”
- “Switch the robot face theme to Quantum Orbit.”

Theme và biểu cảm mặc định là hai thiết lập riêng. Cả 21 biểu cảm (gồm happy, sad, crying, delicious, embarrassed và cool) cùng miệng theo biên độ âm thanh hoạt động với mọi theme.

### Biểu cảm theo mạch hội thoại

Khi backend gửi cảm xúc ngữ nghĩa trong một lượt trả lời, TFT đổi vùng khuôn mặt sang cảm xúc đó. Biểu cảm được giữ qua các lần chuyển `speaking` ↔ `listening`, nên robot không lập tức đổi sang mặt nghe hoặc mặt nói sau mỗi câu. Miệng vẫn theo trạng thái phát âm thanh; vùng chữ, phụ đề và các thành phần thông tin khác không bị thay thế.

- Nếu lượt hội thoại chưa có cảm xúc ngữ nghĩa, khuôn mặt tiếp tục dùng biểu cảm trạng thái `listening` hoặc `speaking` như trước.
- Cảm xúc mới từ backend thay cảm xúc ngữ nghĩa hiện tại. Khi về `idle`, kết nối lại hoặc chuyển sang radio, mặt trở về biểu cảm nghỉ đã cấu hình; trạng thái lỗi dùng biểu cảm buồn.
- Khi TFT đang ưu tiên một nội dung toàn màn hình như bài học, truyện, TV, lịch hoặc thông tin khác, cảm xúc chỉ cập nhật trạng thái khuôn mặt nền. Nội dung ưu tiên không bị giành chỗ; yêu cầu GIF tùy chỉnh được giữ lại tới khi vùng mặt hiện ra.
- Biểu cảm chỉ được áp dụng khi bật **Theo cảm xúc hội thoại**. Tắt tùy chọn này giữ nguyên hành vi biểu cảm trạng thái và biểu cảm nghỉ.

Việc đổi cảm xúc chỉ cập nhật renderer khuôn mặt. Firmware không chuyển toàn màn hình hoặc khởi tạo lại layout trong mỗi gói cảm xúc, tránh nháy nội dung khi hội thoại đổi lượt.

## Gói theme tùy chỉnh

Theme tích hợp không cần microSD. Theme JSON tùy chỉnh ưu tiên lưu ở `/robot/themes/<id>.json` nếu thẻ đang gắn; khi không có thẻ, robot lưu tối đa 4 theme trong NVS. Thẻ microSD chứa tối đa 16 theme tùy chỉnh, tối đa 2 KiB mỗi manifest. GIF chỉ lưu trên microSD; lựa chọn theme đang chạy vẫn được lưu trong NVS.

JSON mẫu:

    {"version":1,"id":"my-aether","name":"My Aether","style":"holo","primary":"#75F5FF","accent":"#A889FF","tear":"#48D7FF","background":"#041326"}

JSON phẳng version 1 gồm đúng tám trường như mẫu; màu dùng #RRGGBB. id dài 1–32 ký tự thường a-z, số, _, -; tên 1–64 byte UTF-8. Các giá trị style hợp lệ là rounded, soft, pixel, holo, orbital, plasma, demon, capybara, shiba và mochi. Gói firmware cũ vẫn tương thích.

Có thể tải gói mẫu trong Dashboard, sửa style và màu, sau đó nhập lại vào SD. Các file mẫu bổ sung nằm trong examples/.

## Luồng và giới hạn kỹ thuật

### Theme hình học V2 (manifest version 3)

MyRobot V2 xuất thêm một object `geometry` có đúng 8 số nguyên. Firmware từ chối khóa thừa/thiếu, số thập phân và giá trị ngoài khoảng; mọi phép biến đổi chỉ chạy trong vùng mặt 240×144. Các trạng thái cảm xúc tiếp tục dùng nét vẽ LVGL hiện có, không nạp ảnh hoặc cấp phát frame buffer mới.

| Khóa | Khoảng hợp lệ | Tác động |
| --- | ---: | --- |
| `eye_scale` | 70–130 | Bề rộng cụm mắt |
| `eye_height` | 70–130 | Chiều cao mắt |
| `eye_y` | -12–12 | Dịch mắt theo trục dọc, pixel thiết kế |
| `eye_roundness` | 0–160 | Tăng/giảm độ bo vùng mắt |
| `mouth_width` | 70–130 | Chiều rộng miệng |
| `mouth_height` | 70–140 | Độ mở/độ cong miệng |
| `mouth_y` | -8–8 | Dịch miệng theo trục dọc, pixel thiết kế |
| `line_weight` | 60–140 | Độ dày nét vector |

Ví dụ manifest V2:

    {"version":3,"id":"aether-custom","name":"Aether tùy chỉnh","style":"holo","primary":"#54E2C0","accent":"#A78BFA","tear":"#64D9FF","background":"#071321","geometry":{"eye_scale":112,"eye_height":105,"eye_y":-2,"eye_roundness":120,"mouth_width":94,"mouth_height":118,"mouth_y":1,"line_weight":110}}

Version 1 (màu) và version 2 (GIF) giữ nguyên ý nghĩa và vẫn được đọc như trước. Khi hình học trở về mặc định, encoder lưu lại version 1; khi có GIF, encoder vẫn dùng version 2. Tùy chọn lưu nội bộ không cần microSD; bộ nhớ NVS giới hạn bốn theme JSON và không chứa pixel/ảnh.

1. Web gọi GET /api/face_themes để đọc catalog; chọn theme qua POST /api/face_themes. MCP dùng self.robot.face_theme với các action list/status/refresh/select.
2. FaceThemeService đọc catalog trên worker riêng: tối đa 7 theme dựng sẵn, 16 theme trên microSD và 4 theme JSON trong NVS. Khi có thẻ, theme mới được lưu trên thẻ; khi không có thẻ, chỉ manifest JSON nhỏ được lưu vào NVS. Chọn theme lưu snapshot đang dùng vào NVS rồi cập nhật display trên application task.
3. RobotEyesView vẽ theo design space 240×144 và tự co theo FaceRegion LVGL. Nền theme phủ toàn layout TFT theo kích thước firmware khai báo; vùng thông tin bên dưới chọn màu chữ có tương phản.
4. Renderer chạy theo timer 40 ms khi mặt đang hiển thị. Ẩn mặt hoặc tắt animation sẽ dừng cập nhật khung hình. GIF được giải mã bởi LVGL trong một widget dùng chung; bộ nhớ ảnh được tái sử dụng giữa các biểu cảm.

Theme GIF PoC cũ với hai file cố định không còn được liệt kê như theme tích hợp. Nếu NVS còn lưu lựa chọn PoC cũ, firmware chuyển lựa chọn về Classic Cyan khi khởi động; dữ liệu trên SD không bị tự ý xóa. Manifest PoC cũ nếu còn trên SD được xem như theme tùy chỉnh và có thể xóa từ Dashboard.

holo và plasma thêm một số lớp hình có opacity; orbital vẽ vòng bằng các đoạn ngắn. Khối lượng vẽ vẫn giới hạn theo mỗi frame để giữ công việc audio và giao diện khác ổn định. Trên TFT 240×240, vùng artwork được scale từ layout hiện có; không cần nhập kích thước màn hình trên webserver.

Nguồn cảm hứng tham khảo: [Kho giao diện DB-ROBOT](https://dbrobot.vn/theme.html). Đây là liên kết tham khảo ý tưởng thư viện theme; artwork và cách dựng trong firmware KyNangSo là bản tự triển khai.

## Nghiệm thu

Build firmware không thay thế kiểm tra thực tế. Sau khi nạp, kiểm tra theme tích hợp và bốn gói tải thêm với idle, happy, sad, crying, delicious, embarrassed, cool, listening và speaking; quan sát phụ kiện, màu chữ bên dưới, tắt/bật animation, rồi đổi theme trong lúc TV hoặc QR đang hoạt động.


## Quản lý theme trên webserver robot

Trang **Dashboard → Biểu cảm robot → Kho theme khuôn mặt** có hai tab. **Theme JSON · Tạo nhanh** cho phép đặt tên/mã, chọn style có sẵn, chỉnh bốn màu và xem preview trực tiếp của cả 21 biểu cảm. Nút **Lưu theme vào robot** gửi manifest version 1 qua API theme hiện có. Firmware ưu tiên ghi `/robot/themes/<id>.json` khi microSD sẵn sàng; nếu không có thẻ, robot lưu tối đa 4 manifest nhỏ trong NVS. ID trùng bị từ chối, không ghi đè. Danh sách bên dưới hiển thị nơi lưu để chọn hoặc xóa đúng theme.

Tab **Theme GIF · Biểu cảm động** giữ quy trình upload nhiều file và mapping thủ công. Mỗi dòng hiển thị ảnh GIF động từ `URL.createObjectURL(File)` trong trình duyệt. Đây là preview cục bộ; file nguồn không được gửi tới robot cho tới khi người dùng bấm cài. Khi chuẩn hóa, web worker xử lý tuần tự từng file rồi gửi từng chunk đã thu nhỏ lên SD; không gom cả bộ GIF vào RAM ESP32. Firmware tiếp tục chỉ nạp GIF cần hiển thị, với cache tối đa hai ảnh theo giới hạn hiện hành.

## Theme GIF biểu cảm từ thẻ nhớ

Dashboard → **Biểu cảm robot → Kho theme khuôn mặt → Theme GIF · Biểu cảm động** cho phép tạo theme GIF nhiều biểu cảm. Có thể chọn nhiều file cùng lúc; tên tiếng Việt không dấu/dấu, khoảng trắng và gạch nối đều được chuẩn hóa. File lạ có thể gán thủ công trong danh sách rồi bấm **Ghi**. Biểu cảm chưa có GIF dùng renderer vẽ sẵn, nên không cần cung cấp đủ file mới cài được theme.

Firmware hỗ trợ 21 khóa GIF: `neutral`, `happy`, `sad`, `angry`, `surprised`, `sleepy`, `confused`, `listening`, `laugh`, `love`, `dizzy`, `distracted`, `devil`, `confident`, `yawn`, `playful`, `speaking`, `delicious`, `crying`, `embarrassed`, `cool`. `speaking` là trạng thái hội thoại; 20 khóa còn lại cũng có thể chọn làm biểu cảm nghỉ. Bốn khóa mới `delicious`, `crying`, `embarrassed`, `cool` được thêm vào cuối danh sách NVS để giữ nguyên các lựa chọn đã lưu trước đó.

Tên trong bộ GIF tham khảo được chuẩn hóa như sau: `Delicious` → `delicious`, `Crying` → `crying`, `Embarrassed` → `embarrassed`, `Cool` → `cool`; các tên còn lại cũng được nhận diện. `Sad` là buồn, khác `Crying` là khóc; `Delicious` khác `Happy`; `Cool` khác `Confident`. Các tên đồng nghĩa vẫn dùng chung khóa: `Relaxed` → `neutral`, `Funny`/`Laughing` → `laugh`, `Kiss`/`Loving` → `love`, `Shocked` → `surprised`, `Silly` → `devil`, `Thinking` → `confused`, `Winking` → `playful`. Nếu chọn nhiều tên đồng nghĩa cùng lúc, uploader sẽ báo trùng khóa; giữ một file hoặc đổi mapping thủ công.

Chọn toàn bộ GIF trong bộ chọn nhiều file. Tên được nhận diện sẽ tự gán; tên thêm hậu tố như `Happy-v2.gif` không tự ánh xạ và cần chọn thủ công. Khi cài, robot đổi tên theo khóa chuẩn như `crying.gif` hoặc `delicious.gif`. Danh sách upload cho phép xem rõ file nào cùng khóa, chỉnh mapping và bỏ file trước khi cài.

Danh sách file đã chọn hiển thị tên, biểu cảm được ánh xạ và trạng thái. “Trùng” nghĩa là nhiều bí danh cùng ánh xạ tới một biểu cảm, không phải tên file giống nhau; ví dụ `Sad.gif` và `Buồn.gif` đều trỏ tới `sad`. Các file trùng khóa được tô vàng hổ phách để báo cần xử lý; file chưa gán được tô xanh. Màu đỏ chỉ dành cho lỗi thao tác thực sự. Có thể đổi biểu cảm trong danh sách thả xuống rồi bấm **Ghi**, hoặc bỏ file. Tên lạ cũng có thể được gán thủ công như vậy. Khi cài, hệ thống chuẩn hóa và lưu theo tên khóa, ví dụ `sad.gif`; mỗi biểu cảm chỉ nhận một GIF.

### Chuẩn hóa và lưu

1. Trình duyệt kiểm tra từng GIF nguồn (tối đa 10 MiB, 512×512, 120 frame), sau đó gửi từng file cho Web Worker cục bộ theo thứ tự. GIF nguồn không được tải lên dịch vụ backend hoặc chép thô vào thẻ SD.
2. Worker ghép frame và transparency/disposal, đổi nền trong suốt sang màu nền theme, thu nhỏ có nội suy, lấy mẫu tối đa 10 fps và giảm palette. Nếu output còn quá lớn, worker lần lượt giảm số màu, kích thước và số frame.
3. Bản cuối có tối đa 160×160, 40 frame từ công cụ chuẩn hóa (firmware chấp nhận tối đa 60 frame) và 256 KiB mỗi biểu cảm. Mỗi file được tải tuần tự thành chunk 32 KiB lên robot; chỉ bản đã chuẩn hóa được ghi lên SD. Cách này tránh cần dung lượng tạm cho toàn bộ GIF nguồn và không để lại file thô khi browser bị đóng giữa chừng.
4. GIF lưu tại `/robot/themes/<id>/<expression>.gif`; manifest version 2 lưu tại `/robot/themes/<id>.json`. Không ghi đè ID đã có. Tối đa 16 theme tùy chỉnh trên một thẻ. Có thể đổi theme khi đang dùng; muốn xóa phải chuyển sang theme khác trước.

### Tải lên robot và giới hạn tài nguyên

- Bộ giải mã/chuẩn hóa chạy trên máy tính hoặc điện thoại của người dùng. Robot chỉ nhận file đã giới hạn kích thước, kiểm tra GIF, lưu lên SD và phục vụ thư viện JavaScript đã nhúng sẵn trong firmware. Ba asset trình duyệt chiếm 64,736 byte dữ liệu nhúng; không có ảnh GIF nào được thêm vào firmware.
- Trên robot chỉ GIF của biểu cảm hiện tại được đọc từ SD. Tối đa hai GIF nén được giữ trong PSRAM cùng lúc (biểu cảm đang hiển thị và biểu cảm mới/chờ chuyển); LVGL dùng một widget và bộ đệm frame chung. GIF được đọc đúng kích thước file, giới hạn 256 KiB, 160×160 và 60 frame.
- Khi phát âm thanh từ thẻ SD, firmware hoãn đổi GIF để tránh tranh chấp đọc thẻ; khuôn mặt vẽ sẵn tiếp tục hoạt động. Worker xử lý riêng, không chặn application/audio task. Khi theme GIF lỗi, renderer procedural tiếp tục hiển thị.
- MicroSD là tùy chọn. Khi không có thẻ, các theme firmware và theme JSON hiện có tiếp tục hoạt động. Theme GIF tùy chỉnh cần thẻ để nạp biểu cảm sau khởi động.
- Xóa theme tùy chỉnh sẽ xóa manifest và toàn bộ thư mục GIF tương ứng; firmware không cho xóa theme đang được chọn hoặc theme dựng sẵn.

### Kiểm tra trước khi dùng

Cài firmware mới, gắn thẻ SD, mở Dashboard, tạo theme với một GIF nguồn nhỏ trước, rồi chọn theme trong danh sách. Kiểm tra lần lượt các trạng thái đã gán và các trạng thái dự phòng. Sau đó thử nghe nhạc từ thẻ để xác nhận hình procedural vẫn hoạt động và việc đổi GIF không làm gián đoạn âm thanh. Việc chuẩn hóa GIF mới đã được kiểm tra bằng harness trình duyệt và build; cần xác nhận trực quan trên robot sau khi nạp firmware.

GIF Cherry dùng trong lần nghiệm thu PoC trước đó là asset do người dùng cung cấp; chỉ chia sẻ GIF mà bạn có quyền sử dụng. Chi tiết PoC cũ và thử nghiệm thẻ nhớ được giữ bên dưới như lịch sử, không phải quy trình cài theme hiện hành.

### Ghi nhận thử nghiệm microSD và bộ nhớ

Trên robot thử nghiệm, đọc thư mục từng thất bại với `allocate_dma_buf: not enough mem` khi heap DMA nội bộ thấp và phân mảnh; log lỗi đã xuất hiện trước khi bật GIF. `SdStorage` dành sẵn một sector DMA 512 byte lúc khởi tạo và gắn lại bộ đệm sau khi mount thẻ 512-byte-sector, dưới khóa I/O hiện có. Thẻ có sector lớn hơn vẫn dùng cách cấp phát của ESP-IDF. Giao dịch không thẳng hàng được chia theo sector nên có thể giảm tốc độ; đo thử file tạm 64 KiB đã ghi/đọc đúng SHA-256/xóa được, nhưng chưa đo throughput upload, nhạc và ảnh. Lỗi `stat` khi tải file giờ chỉ trả “không tìm thấy” với `ENOENT`; lỗi I/O khác được giữ nguyên.

Cấu hình board đặt `CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL=0` để các cấp phát tổng quát đủ điều kiện ưu tiên PSRAM, giữ heap nội bộ cho DMA và các vùng bắt buộc. `CONFIG_MBEDTLS_HARDWARE_AES=y` vẫn bật. Sau khi nạp qua UART ngày 17/11/2026, API đo khoảng 64–68 KiB RAM nội bộ còn trống, block lớn nhất khoảng 31 KiB; một lệnh web chat qua MQTT hoàn tất và robot trả lời, không thấy lỗi cấp phát AES trong lượt này. Đây là kết quả trên cấu hình và robot hiện tại, chưa chứng minh mọi tải đồng thời đều an toàn.

### Lịch sử nghiệm thu GIF PoC trên robot

Ngày 17/11/2026, hai GIF Cherry mẫu (160×160, khoảng 12,5 fps) được lưu ở `/robot/themes/gif-poc/`, kiểm tra lại SHA-256 và chọn làm theme trên robot thật qua COM13. Người dùng xác nhận ảnh động khá mượt và dòng chữ phía dưới rõ. Theme vẫn là `gif-poc` sau lượt TV và robot đã trở lại `idle` khi gửi lệnh dừng.

Trên firmware cuối có AES phần cứng bật, lệnh chat MQTT hoàn tất. Lượt TV tiếp theo giữ trạng thái `playing` khoảng 21,6 giây; bộ đếm lên 215 frame, audio position lên 21.580 ms và tốc độ báo cáo xấp xỉ 9–11 fps. Lệnh dừng trả `stopped`, sau đó API báo robot `idle`, Wi-Fi còn kết nối và theme `gif-poc` vẫn active. Đây là telemetry của phiên chạy ngắn; chưa xác nhận bằng tai hình/tiếng đồng bộ trong lượt này và chưa thay thế nghiệm thu dài.

PoC ban đầu chỉ chuyển GIF `idle`/`talking`. Tính năng theme GIF 21 trạng thái hiện thay thế định dạng đó. Theme tích hợp cũ `gif-poc` vẫn phát hai GIF này ở trạng thái neutral/speaking; các cảm xúc còn lại dùng renderer vẽ sẵn. GIF `speaking` là ảnh động theo trạng thái, không lip-sync theo âm thanh.
