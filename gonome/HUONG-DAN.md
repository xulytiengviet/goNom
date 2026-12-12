# goNom Unicode — bản tích hợp thử nghiệm
Windows: cài NomIME từ https://github.com/PhuongVienCac/NomIME/releases/ và mở một lần.
Giải nén gói CI, chạy Install-goNom.cmd, triển khai lại (Redeploy) rồi chọn goNom TELEX hoặc VNI (F4/Ctrl+`).
Nếu đã có default.custom.yaml, thêm hai schema vào patch/schema_list, không xóa cấu hình cũ.
Cần librime có Lua và các dependency của goNom (cangjie5, OpenCC hn.ini).
Không phân phối lại từ điển riêng của NomIME. Tắt UniKey/EVKey hoặc chuyển ABC trước khi dùng.
Chỉ Unicode. Khung gợi ý yêu cầu Hana Pro (người dùng tự cài font hợp pháp); font văn bản đích do ứng dụng đích quản lý.
Gợi ý cấu hình 12 mục/trang; phím 1–9 chọn ứng viên. VNI ưu tiên phím dấu nếu có alias hợp lệ; Tab chuyển sang pha chọn số, 1–9 đi qua selector. Space tách âm; Enter dùng cơ chế Quốc ngữ sẵn có của goNom. Trái/phải hoặc +/- chuyển trang, lên/xuống và PageUp/PageDown do frontend xử lý. Không cam kết frontend hiển thị đủ 12 hay mở rộng khung nếu bản NomIME giới hạn.
Bộ sinh alias dùng UniKey thực tế từ fcitx5-unikey, kiểm tra VNI và Telex đều ra đúng Unicode; runtime Lua đọc bảng, không chạy native UniKey theo từng phím. Đây chưa phải native TSF mới.
UniKey 3.62 nguồn tham khảo lịch sử; không chép mã Windows cũ hay binary. Giữ ghi công Phạm Kim Long, fcitx, Mike Vo, Keepout2010, Phương Viên Các.
