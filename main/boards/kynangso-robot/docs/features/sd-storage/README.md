# Duyệt và quản lý microSD

Dashboard **Thẻ nhớ** hiển thị cấu trúc thư mục ở cây bên cạnh danh sách file. Chọn tên thư mục trong cây để mở đúng đường dẫn làm việc. Dùng nút mũi tên ở đầu nhánh để thu gọn hoặc mở các thư mục con. Bộ lọc file áp dụng cho trang danh sách đang hiển thị.

## Cache cấu trúc

Khi trang được mở, firmware đọc danh sách thư mục bằng API phân trang hiện có. Cây được cache dưới dạng JSON trong `localStorage`, hiển thị cache sẵn có trước rồi quét lại một lần trong lượt mở trang. Nút làm mới cây buộc đọc lại. Tạo thư mục, xóa mục, tải file hoặc thay đổi trạng thái thẻ sẽ làm mất hiệu lực cache.

Để tránh quét kéo dài trên thẻ lớn, cây giới hạn độ sâu 12 và 1.800 thư mục. Danh sách file vẫn dùng phân trang firmware hiện có.
