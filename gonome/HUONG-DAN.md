# goNom Unicode — Windows x86/x64 per-user
- Windows 10 32-bit: chọn win32-x86. Windows 10/11 64-bit: chọn win64-x64.
- **goNomPortable.exe**: giải nén toàn bộ gói vào thư mục người dùng, ví dụ Documents/goNom; mở trực tiếp, không cần cài NomIME, không cần Administrator. Đây là trình soạn thảo Hán Nôm độc lập, không phải IME toàn hệ thống. Gõ từng âm, chọn ứng viên, sao chép sang ứng dụng khác. Không đăng ký TSF/Registry. Font Hana Pro/Hana KaiTi cần có sẵn hoặc được cài hợp pháp cho người dùng.
- **goNomSetup.exe**: chỉ khi NomIME đã được cài và khởi tạo. Cài schema vào AppData của tài khoản hiện tại. Không yêu cầu quyền quản trị. NomIME chính thức có installer yêu cầu admin, không được đóng gói ở đây.
- Hai EXE chưa ký số, không chạy nếu Windows/Chrome cảnh báo. Không tắt bảo vệ hệ thống.
- Portable tra cứu chính xác mã từ điển và bảng alias UniKey đã kiểm chứng; không có phân đoạn cụm từ Rime, không thay thế giao diện NomIME gốc. 12 mục/trang, 1–9 chọn, Tab đổi pha VNI, Enter xuất chữ Việt, Space thêm âm Việt và khoảng trắng, nút Chọn dòng dùng cho mục 10–12.
# goNom Unicode — Native Win32 security preview
Cài NomIME từ https://github.com/PhuongVienCac/NomIME/releases/ và khởi động ít nhất một lần.
Gói goNom-Rime-config chỉ chứa cấu hình, dữ liệu và Lua; không có CMD, BAT, PS1, EXE hay DLL. Sao lưu dữ liệu Rime, sao chép các schema, dictionary và lua vào %APPDATA%\NomIME. Nếu có tập tin cùng tên khác nội dung, kiểm tra trước khi thay thế.
Gói goNom win32-x86 / win64-x64 tùy chọn chứa goNomSetup.exe và thư mục payload bên cạnh. Không chạy nếu Windows/Chrome cảnh báo. Chương trình C++ Win32 không yêu cầu administrator, không chạy PowerShell, không mở mạng, kiểm tra SHA-256 nhúng khi build, không ghi đè cấu hình khác nội dung. Chưa ký Authenticode.
Thêm hai schema gonome-telex và gonome-vni vào patch/schema_list trong default.custom.yaml (giữ nguyên các cấu hình cũ). Nếu chưa có file, installer native tạo mới. Redeploy trong NomIME, F4 chọn kiểu gõ.
Tắt UniKey/EVKey hoặc chuyển English/ABC. VNI ưu tiên số tạo dấu hợp lệ; Tab chuyển pha chọn số 1–9. Space tách âm; Enter xuất Quốc ngữ. Trái/phải hoặc +/- chuyển trang. Up/Down/PageUp/PageDown và kích thước khung do frontend xử lý.
Cấu hình 12 ứng viên, Hana Pro (tự cài font hợp pháp). Font văn bản do ứng dụng đích quản lý. Unicode only. Cần Rime Lua, cangjie5, OpenCC hn.ini.
UniKey fcitx5 C++ xác minh alias khi build; runtime vẫn là Rime/Lua. Không phải TSF native mới; không chứa từ điển riêng của NomIME.
Giữ ghi công Phạm Kim Long, fcitx, Mike Vo, Keepout2010, Phương Viên Các.
