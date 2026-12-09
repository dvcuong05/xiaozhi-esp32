# ☯️ Phong thủy Bát Trạch trên TFT

Firmware nhận một kết quả Kua đã rút gọn từ backend, không nhận năm sinh hay
thông tin căn nhà.

## 📺 Thẻ kết quả

Thẻ dùng cùng LVGL view và vòng đời 30 giây như thần số học:

1. Hiện số Kua lớn và nhóm Đông/Tây tứ mệnh.
2. Hiện bốn hướng tham khảo, theo thứ tự backend cung cấp.
3. Nếu có hướng người dùng đang xét, hiện ghi chú ngắn về hướng đó.
4. Nội dung dài cuộn liên tục; hết 30 giây thì trở lại giao diện trước đó.

Trong khi TFT giữ thẻ, robot có thể tiếp tục đọc kết quả. View/timer được tái sử
dụng; không tạo task nền, ảnh nền bitmap hoặc buffer lớn riêng cho phong thủy.

## 🔌 Event Device Bridge

```json
{
  "type": "feng_shui.reading",
  "kua": 7,
  "profile": "Tây tứ mệnh",
  "section_title": "HƯỚNG CÁT THEO KUA",
  "headline": "Tây Bắc · Tây Nam · Đông Bắc · Tây",
  "suggestion": "Hướng Đông Nam không thuộc nhóm bốn hướng cát theo cách tính này.",
  "accent": "BÁT TRẠCH · KUA 7",
  "disclaimer": "Tham khảo văn hóa, không thay tư vấn."
}
```

Firmware chỉ nhận Kua 1–9 (trừ 5), từ chối trường rỗng/quá dài hoặc ký tự điều
khiển. Backend V1.1 có thể gửi tiêu đề theo bối cảnh như “HƯỚNG BÀN LÀM VIỆC”;
giới hạn payload hiện có vẫn được giữ. Tổng dữ liệu gửi xuống không chứa ngày,
giờ sinh hay múi giờ. `numerology.reading` cũ vẫn được hỗ trợ và hiển thị qua cùng
view. Không cần thay firmware cho phần nâng độ chính xác phép tính.

## 🛡️ Giới hạn hiển thị

Thẻ là nội dung văn hóa/giải trí. Robot không suy luận chất lượng căn nhà, không
đưa khuyến nghị về kết cấu/an toàn và không thay khảo sát thực tế. Firmware chỉ
trình bày kết quả backend. Backend dùng ngày sinh đầy đủ để xác định năm Kua theo
mốc Lập Xuân; chỉ năm sinh thì kết quả được đánh dấu tạm tính. Công thức và quy
ước năm được ghi tại
`xiaozhi-kynangso-services/docs/features/feng-shui/README.md`; cách định tuyến
nằm trong [bộ MCP dùng chung](../cultural-readings/README.md).

## ✅ Trạng thái

Chủ robot đã thử câu “xem phong thủy” trên robot và xác nhận kết quả Kua hiện
trên TFT. Cùng thẻ hiển thị với thần số học; nội dung là tham khảo văn hóa, không
phải đánh giá căn nhà hoặc tư vấn an toàn xây dựng.
