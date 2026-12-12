# Xưởng kịch bản robot

Mở **Dashboard → Chuyển động → Xưởng kịch bản**. Bấm một khối để thêm vào cuối bài diễn. Dùng **↑**, **↓** để đổi thứ tự hoặc **×** để bỏ khối.

Bấm **▶ Chạy thử** để robot chạy các khối hiện tại ngay, kể cả khi chưa đặt mã bài hoặc chưa gắn microSD. Bản nháp vẫn nằm trên trang để bạn sửa tiếp. Nút **■ Dừng** hủy bài đang chạy.

| Khối | Cách dùng |
| --- | --- |
| 🛞 Di chuyển | Chọn tiến, lùi, trái hoặc phải. Mỗi khối chạy tối đa 30 giây. |
| 😊 Biểu cảm | Chọn gương mặt và thời lượng hiển thị. |
| ✨ Đèn Edison | Chọn hiệu ứng. Bật công tắc Edison và chọn chế độ tự động để thấy hiệu ứng. Thời lượng trên khối là khoảng chờ trước bước sau. |
| ⏳ Chờ | Chèn một khoảng nghỉ trước khi chạy khối tiếp theo. |

### ⏱ Thời lượng và an toàn chuyển động

Đây là giới hạn riêng của Xưởng kịch bản, không phải giới hạn phần cứng của
động cơ. Một khối hiện chạy tối đa **30 giây**. Firmware làm mới lệnh motor mỗi
8 giây với timeout 9 giây để không vượt chốt 10 giây của bộ điều khiển chung mà
vẫn giữ bánh chạy liên tục. Nút **Dừng** ngắt lệnh hiện tại ngay lập tức.

Tổng bài vẫn tối đa 60 giây. Chỉ đổi ô nhập trên web thì firmware sẽ từ chối
thời lượng vượt giới hạn; cả giao diện và bộ kiểm tra kịch bản phải cùng hỗ trợ.

Ví dụ ghép **Vui 1 giây → Tiến 0,4 giây → Ăn mừng 1 giây → Lùi 0,4 giây**. Đặt mã `chao-ban`, mở **Lưu và mở bài diễn**, bấm **Lưu bài mới**, chọn bài trong danh sách rồi bấm **Phát bài đã lưu**. Đặt robot trên sàn trống trước khi chạy bài có bánh xe. **Dừng** hủy các bước còn lại và dừng bánh xe.

Nói **“Phát kịch bản chào bạn, mã chao-ban”** để phát bài đã lưu. Lệnh dùng `self.robot.be_lively` với `mode=script` và `name=chao-ban`. Nói **“Dừng robot”** để hủy bài đang chạy.

Mỗi bài có tối đa 24 khối và tổng thời lượng 60 giây. Bài nằm tại `/robot/scripts/<mã>.json` trên microSD. Mã gồm tối đa 24 chữ thường không dấu, chữ số hoặc dấu gạch ngang. Có thể mở một bài để chỉnh rồi lưu bằng mã mới. Dừng phát nhạc từ microSD nếu thẻ báo đang bận.

Trang hiển thị trang đầu của thư mục, tối đa 24 mục. Bạn vẫn có thể gọi mã bài khác bằng giọng nói.

Ý tưởng ghép khối tham khảo tài liệu [Dạy Lily](https://docs.vuitv.dev/tinh-nang/day-lily/).

## ✅ Còn gì cần nghiệm thu?

Nếu đã thử các khối thông thường, chỉ cần xác nhận hai ca biên sau (nếu chưa
thử):

1. Chạy một khối **Tiến** rồi bấm **■ Dừng** khi bánh xe còn đang quay. Bánh xe
   phải dừng và các khối sau không được chạy tiếp.
2. Lưu một bài lên microSD, tải lại trang Dashboard rồi phát bài đã lưu; nếu
   thường dùng lệnh thoại, thử thêm câu “Phát kịch bản …, mã …”.

Với khối di chuyển dài, đặt robot trên sàn trống, ở trong tầm tay và sẵn nút
**Dừng**; không chạy gần mép bàn/cầu thang. Nếu hai ca này đã đạt cùng các khối
bạn đã thử, có thể xác nhận Xưởng kịch bản hoàn tất.
