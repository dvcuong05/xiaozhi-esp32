# Kế hoạch máy chủ thoại KyNangSo tự host

> **Trạng thái:** đã lập kế hoạch, chờ thảo luận và chốt các quyết định hạ tầng.
> Chưa triển khai, chưa đổi endpoint của robot production và chưa thay hệ thống
> thoại đang hoạt động.

Tài liệu này mô tả lộ trình đánh giá, dựng staging và chuyển dần sang máy chủ
thoại tự host. Mục tiêu là tự kiểm soát luồng hội thoại, danh mục MCP và định
tuyến nhiều robot, đồng thời giữ nguyên các tính năng robot và dịch vụ KyNangSo
đang chạy.

## 🎯 Mục tiêu và phạm vi

- Tự vận hành máy chủ nhận phiên thoại của robot qua giao thức XiaoZhi.
- Tự chọn và cấu hình ASR, LLM, TTS; giai đoạn đầu có thể tiếp tục dùng API bên
  ngoài để VPS không phải chạy mô hình nặng.
- Kết nối các tool MCP phía robot và các dịch vụ KyNangSo đang có.
- Hỗ trợ định tuyến lệnh đúng robot bằng danh tính thiết bị, sẵn sàng mở rộng
  cho nhiều robot.
- Xác định nơi áp giới hạn số tool và xây cách chọn danh mục tool phù hợp với
  server/model thực tế.
- Có staging, canary và đường quay lui trước khi chuyển người dùng.

### Chưa nằm trong giai đoạn đầu

- Huấn luyện hoặc tự host mô hình ASR/LLM/TTS trên VPS.
- Thay thế `xiaozhi-kynangso-services`, admin board, Device Bridge hay kho dữ
  liệu chỉ để đổi máy chủ hội thoại.
- Chuyển tất cả robot hoặc thay stable OTA trong một lần.
- Xem việc tự host là cách tự động loại bỏ giới hạn của model/provider. Trần
  tool vẫn phụ thuộc từng server, adapter và model.

## 🧭 Kiến trúc mục tiêu

Sơ đồ là hướng thiết kế để thảo luận. Ranh giới chính xác giữa MCP endpoint và
Device Bridge cần được xác nhận ở giai đoạn khảo sát, tránh hai đường cùng thực
thi một lệnh.

```mermaid
flowchart LR
    R[Robot KyNangSo<br/>ESP32-S3]
    V[Máy chủ thoại tự host<br/>OTA + WSS + session]
    A[ASR / LLM / TTS<br/>API trước, local sau nếu cần]
    G[Bộ điều phối MCP<br/>lọc theo miền và phiên]
    K[Dịch vụ KyNangSo<br/>TV, nhạc, thị trường, lịch]
    D[Device Bridge<br/>định tuyến theo device_id]

    R <-->|Âm thanh, trạng thái, MCP thiết bị| V
    V <-->|Nhận dạng, suy luận, tổng hợp tiếng nói| A
    V <--> G
    G <-->|Tool nghiệp vụ| K
    K <-->|Lệnh và trạng thái robot| D
    D <-->|WSS riêng cho thiết bị| R
```

### Nguyên tắc giữ ranh giới

| Thành phần | Vai trò dự kiến | Điều cần giữ |
| --- | --- | --- |
| Firmware robot | Thu/phát âm thanh, wake word cục bộ, MCP thiết bị, TFT và webserver | Không đưa bí mật dùng chung vào firmware; không chuyển việc nặng xuống ESP32. |
| Máy chủ thoại | OTA discovery, WSS session, điều phối ASR/LLM/TTS và MCP | Quản lý tool list, cấu hình model, phiên và lỗi thoại. |
| `xiaozhi-kynangso-services` | Dịch vụ sản phẩm, MCP nghiệp vụ, Device Bridge, admin và dữ liệu KyNangSo | Giữ nguyên dữ liệu/volume đang chạy; không nhân đôi logic nghiệp vụ khi chưa có lý do. |
| Nhà cung cấp AI | ASR, LLM hoặc TTS nếu chọn API ngoài | API key chỉ ở server; ghi nhận chi phí, timeout, quota và chính sách dữ liệu. |

## 🪜 Lộ trình theo giai đoạn

Mỗi giai đoạn có cổng nghiệm thu. Chỉ sang giai đoạn sau khi đầu ra và rủi ro
của giai đoạn trước đã được xem xét.

### 0. Khảo sát hệ thống hiện tại

**Việc cần làm**

1. Xác nhận endpoint OTA và WSS mà robot đang nhận; xác định cấu hình đến từ
   firmware build, OTA hay trang quản trị. Không ghi token hoặc API key vào docs.
2. Vẽ luồng khởi tạo phiên: robot hello, server hello, MCP initialize/list,
   truyền audio, tool call, phản hồi TTS và kết thúc phiên.
3. Lập inventory tool chia theo nguồn: firmware, MCP nghiệp vụ KyNangSo,
   user-only và tool quản trị.
4. Ghi nhận cách Device Bridge hiện chuyển lệnh và trạng thái theo `device_id`;
   xác định MCP nào phải đi qua bridge và MCP nào kết nối trực tiếp với voice
   server.
5. Thu baseline hiện tại: thời gian phản hồi đầu tiên, độ trễ TTS, độ ổn định
   WSS, lỗi tool và những luồng media/hội thoại cần giữ.
6. Kiểm tra VPS hiện tại: CPU/RAM/disk/network, port, TLS, Docker, volume và
   dung lượng còn trống; quyết định có thể colocate staging hay cần host riêng.

**Đầu ra:** sơ đồ thực tế, inventory tool, baseline và danh sách rủi ro; không
còn giả định về endpoint đang hoạt động.

### 1. Chọn nền tảng và chế độ triển khai

Đánh giá `xinnan-tech/xiaozhi-esp32-server` trên phiên bản/tag cụ thể, không
triển khai từ nhánh cập nhật tự do. So sánh hai hướng cài đặt của dự án:

| Hướng | Khi phù hợp | Điểm cần quyết định |
| --- | --- | --- |
| Cài tối giản | Dựng canary nhanh, cấu hình bằng file, dùng API ngoài và giữ admin KyNangSo làm nơi quản lý chính | Xác nhận đủ định tuyến robot và MCP cần thiết. |
| Cài đầy đủ module | Cần quản lý user/agent/device trong console của server thoại | Đánh giá trùng vai trò với admin board KyNangSo, DB, vận hành và phân quyền. |

**Việc cần làm**

- Pin commit/tag, đọc giấy phép, quy trình cập nhật, cấu hình backup và các cảnh
  báo bảo mật upstream.
- Chốt API ASR/LLM/TTS đầu tiên, ngôn ngữ tiếng Việt, giọng đọc, streaming,
  quyền lưu audio/transcript và cách quản lý key.
- Chốt dự kiến số robot và số phiên thoại đồng thời; dùng con số này để tính tài
  nguyên, không suy từ cấu hình tham khảo của upstream.
- Kiểm tra hướng kết nối MCP nghiệp vụ: MCP endpoint mà server thoại hỗ trợ,
  hay adapter riêng nối với KyNangSo services.

**Cổng quyết định:** chọn triển khai tối giản hay đầy đủ module, chọn provider
ban đầu và xác nhận license/nguồn lực chấp nhận được.

### 2. Dựng staging cô lập

1. Tạo stack Compose và cấu hình riêng, không dùng lại tên project, network,
   volume hoặc database production.
2. Ưu tiên hostname staging riêng và TLS/WSS; giới hạn firewall chỉ mở các port
   thật sự cần cho OTA, WSS và quản trị.
3. Đưa API key, mật khẩu DB và token vào secret/config ngoài Git; thiết lập xoay
   key và không ghi bí mật vào log.
4. Bắt đầu bằng API ASR/LLM/TTS để đo luồng trước. Chỉ cân nhắc ASR/TTS local
   sau khi có số đo chi phí, độ trễ và tài nguyên.
5. Thiết lập health check, log có cấu trúc, cảnh báo lỗi kết nối/model và backup
   cấu hình/dữ liệu cần giữ.
6. Ghi lại chính xác commit upstream, image digest, cấu hình, port, volume và
   lệnh khởi động/rollback.

**Cổng nghiệm thu:** staging chạy độc lập; stop/recreate staging không thể xóa
hoặc làm gián đoạn volume và container production.

### 3. Nối một robot canary

1. Chọn một robot thử nghiệm; không thay cấu hình stable cho cả fleet.
2. Dùng cơ chế chuyển endpoint đã xác minh ở giai đoạn 0. Ưu tiên cấu hình
   canary/OTA riêng hoặc firmware thử nghiệm có thể quay lui; không giả định
   đổi URL trong một API nào đó nếu chưa kiểm chứng.
3. Kiểm tra WSS TLS, xác thực thiết bị, hello/handshake, đồng hồ, reconnect và
   firmware compatibility.
4. Kiểm tra hội thoại tiếng Việt từ wake word đến ASR, LLM, TTS, phát loa và
   ngắt lời; ghi lại từng mốc thời gian.
5. Khi canary lỗi, đưa robot về endpoint cũ và xác nhận phiên thoại khôi phục.

**Cổng nghiệm thu:** robot canary nói-nghe ổn định, lỗi có thể truy ra log và
rollback đã được thực hiện thật trong staging.

### 4. Tích hợp MCP và xử lý giới hạn tool

1. Nối MCP tool của robot với voice server; xác nhận `tools/list` và
   `tools/call` đúng schema, timeout và quyền gọi.
2. Nối tool nghiệp vụ KyNangSo; giữ tool TV, nhạc, radio, thị trường và lịch
   dùng chung service đang có, không tạo bản sao logic.
3. Kiểm tra toàn bộ lệnh có định tuyến đúng `device_id`; thử ít nhất hai thiết
   bị để phát hiện nhầm lệnh chéo.
4. Đo tool list ở các mức dưới, bằng và trên 32; xác nhận server có lọc, từ
   chối hay âm thầm bỏ phần dư. Ghi rõ giới hạn server và model đã thử.
5. Thiết kế tool broker theo miền (robot, media, lịch, dữ liệu) để chỉ cung cấp
   cho model nhóm cần trong phiên/ý định. Nếu provider hỗ trợ mức cao hơn thì
   cấu hình qua backend, không đóng đinh con số 32 trong firmware.
6. Giữ thao tác nguy hiểm/quản trị ở user-only; không đưa reboot, OTA hoặc thao
   tác quản trị vào danh sách model gọi tự do.

**Cổng nghiệm thu:** mọi nhóm tool yêu cầu đều được gọi thành công; không mất
tool âm thầm, không gọi nhầm robot, và danh sách gửi model nằm trong giới hạn
đo được.

### 5. Soak test và kiểm tra tải

- Chạy hội thoại nhiều vòng liên tục, gồm câu hỏi thường, MCP, TTS dài, ngắt lời,
  mất Wi-Fi/WSS, API timeout và reconnect.
- Chạy các tính năng robot có xung đột tài nguyên: nhạc/radio, Live TV, màn hình,
  touch và Device Bridge; xác nhận không làm nghẽn phát audio hoặc lệnh dừng.
- So sánh baseline với staging: thời gian phản hồi đầu tiên, tỷ lệ ASR/TTS lỗi,
  thành công MCP, reconnect, CPU/RAM và lưu lượng.
- Tăng số phiên đồng thời theo quy mô pilot và dự báo sử dụng; xác nhận headroom
  trước khi nhận nhiều robot.
- Kiểm tra log không chứa transcript/audio hoặc secret ngoài chính sách đã
  chốt; có thể xóa dữ liệu theo yêu cầu.

**Cổng nghiệm thu:** không có lỗi nghiêm trọng, nhầm định tuyến hay suy giảm
đáng kể so với baseline; các ngưỡng mục tiêu được chốt trước khi chạy tải.

### 6. Canary production và mở rộng

1. Sao lưu cấu hình và xác nhận endpoint cũ vẫn hoạt động.
2. Chuyển một robot nội bộ sang server mới; theo dõi WSS, hội thoại, tool call,
   lỗi provider và tài nguyên trong thời gian đã thống nhất.
3. Chỉ mở thêm nhóm robot sau khi canary đạt ngưỡng; mỗi lô phải có phương án
   quay lại endpoint cũ.
4. Không ghi firmware mới lên stable OTA chỉ để đổi voice endpoint nếu có thể
   điều khiển qua cấu hình server/OTA tương thích.
5. Sau khi chuyển xong, vẫn giữ stack cũ và quy trình rollback trong giai đoạn
   ổn định đã thống nhất.

### 7. Bàn giao vận hành

Hoàn thiện runbook tiếng Việt cho cài đặt, cập nhật pinned release, cấu hình
provider, thêm MCP, cấp/thu hồi robot, backup/restore, giám sát, xử lý sự cố WSS,
và quay lui. Tách rõ bước đã tự động hóa khỏi bước cần thao tác thủ công.

## ✅ Tiêu chí hoàn tất

- Robot canary kết nối WSS có TLS tới server mới và có đường rollback đã thử.
- Hội thoại tiếng Việt, phát tiếng nói, ngắt lời và reconnect đạt ngưỡng đã chốt.
- MCP thiết bị và MCP KyNangSo hoạt động; mọi lệnh đúng thiết bị.
- Không tool bắt buộc nào bị cắt âm thầm; giới hạn tool của server/model được đo
  và tài liệu hóa.
- Không có thay đổi không chủ ý lên production DB, volume, stable OTA hoặc robot
  chưa được chọn làm canary.
- Có monitoring, backup, runbook và quy trình cập nhật/rollback.

## ⚠️ Rủi ro và cách giảm thiểu

| Rủi ro | Cách xử lý trong kế hoạch |
| --- | --- |
| Upstream thay đổi protocol hoặc cấu hình | Pin phiên bản, kiểm thử staging và đọc release notes trước khi nâng. |
| Upstream chưa được đánh giá bảo mật production | Rà soát xác thực, phân quyền, TLS, dependency, firewall và dữ liệu trước khi mở công khai. |
| Giới hạn tool khác nhau theo server/model | Đo tool list thực tế, lọc theo miền và kiểm thử biên; không mặc định một mức chung. |
| API AI phát sinh chi phí hoặc quota | Theo dõi usage theo provider/robot, đặt ngân sách và timeout; giữ cơ chế đổi provider. |
| Gửi nhầm lệnh giữa nhiều robot | Ràng buộc tool call với `device_id`, kiểm thử song song và ghi audit không chứa bí mật. |
| Tăng tải gây trễ thoại hoặc nghẽn dịch vụ hiện có | Staging cô lập, đo headroom và chỉ scale sau load test. |
| Thay endpoint làm mất liên lạc robot | Chuyển canary riêng, giữ endpoint cũ và thử rollback trước rollout. |

## 🗣️ Các quyết định để thảo luận tiếp

1. Dùng VPS KyNangSo hiện tại hay cấp host riêng cho staging/production?
2. Dùng cài tối giản và giữ admin KyNangSo, hay cần console quản lý user/agent
   của upstream?
3. Provider ASR, LLM, TTS nào được phép dùng; API ngoài trước hay yêu cầu local?
4. Bao nhiêu robot và bao nhiêu phiên đồng thời cần phục vụ trong giai đoạn đầu?
5. Dữ liệu hội thoại nào được lưu, lưu trong bao lâu và ai có quyền xem/xóa?
6. Cơ chế nào hiện được dùng để cấp endpoint OTA/WSS riêng cho một robot canary?

## 📚 Tài liệu tham chiếu

- [Mã nguồn xiaozhi-esp32-server](https://github.com/xinnan-tech/xiaozhi-esp32-server)
- [Tổng quan tính năng và lựa chọn triển khai](https://github.com/xinnan-tech/xiaozhi-esp32-server/blob/main/docs/readme/README_en.md)
- [Hướng dẫn triển khai](https://github.com/xinnan-tech/xiaozhi-esp32-server/blob/main/docs/Deployment.md)
- [Tích hợp MCP endpoint](https://github.com/xinnan-tech/xiaozhi-esp32-server/blob/main/docs/mcp-endpoint-integration.md)
- [Giao thức WebSocket trong firmware](../../../../../../docs/websocket.md)
- [Device Bridge KyNangSo](../device-bridge/README.md) · [OTA firmware](../firmware-ota/README.md)
- [Roadmap tính năng robot](../../FEATURE_ROADMAP.md)

**Lưu ý bảo mật:** README upstream hiện cảnh báo người triển khai phải tự bảo vệ
hệ thống và rà soát điều khoản của các nhà cung cấp AI bên thứ ba. Đây là điều
kiện trước production, không phải bước có thể bỏ qua.
