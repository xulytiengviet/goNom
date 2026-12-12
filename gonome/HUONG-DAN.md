# goNom v1.1 single-file preview (not accepted)
See RELEASE-GATE.md. One goNom.exe per x86/x64, no admin, no NomIME required for the standalone editor. Do not execute if security warnings occur. Font/data embedded; font goNom Han from Minh Nguyen (OFL), Nom Na Tong (MIT) and Jigmo (CC0), not Hana Pro. No official download until release gates pass.

## v1.2 development
VNI tích hợp: gõ bang82 để được bằng, dùng Tab để ưu tiên chọn số; không bật UniKey đồng thời. Unicode từ UniKey/EVKey: chọn chế độ này, bật VNI ở UniKey, gõ bằng hoặc dán Unicode. Telex bawngf tương đương. Gợi ý rộng chỉ với mã ASCII không dấu; có thể tắt. 12 ứng viên mặc định, mở rộng tối đa 60 chữ đơn, tự điều chỉnh số cột cho cụm nhiều chữ; chuột chọn. Space nối âm, cụm từ từ điển trước, ghép âm giới hạn 240; Enter ra Quốc ngữ. Chưa kiểm định giao diện Windows sạch, không phát hành chính thức.

## v1.3 UI development
Font giao diện goNom UI (Noto Sans, OFL), nhúng offline. Font goNom Han giữ nguyên. Cửa sổ co giãn theo DPI; A−/A+ điều chỉnh chữ Hán Nôm, lưới và văn bản. Kiểm thử hình học và kiểm tra glyph tiếng Việt tự động; vẫn cần QA trực quan Windows sạch. v1.3 đã vượt CI; liên kết tải cập nhật theo báo cáo đúng bản.

## v1.4 — tất cả ứng viên một âm
Tất cả mở rộng khung, không cắt danh sách một âm. Chọn Gợi ý rộng để thêm các âm khác dấu khi gõ ASCII không dấu; nếu nhập có dấu, tra mọi khóa đã xác minh cho đúng âm. Chữ trùng mã Unicode chỉ hiện một lần; IVS giữ riêng. Dùng |<, <, >, >|, cuộn chuột, trái/phải, +/- và PageUp/PageDown để xem hết các trang; Ctrl+Home/End tới đầu/cuối, F2 chọn chữ đang đánh dấu. Số 1–9 chọn trên trang, Tab ưu tiên chọn số khi dùng VNI. Ghép cụm nhiều âm vẫn giới hạn 240 tổ hợp sinh tự động, không phải giới hạn tra một âm. Từ điển và font offline, không gọi API của tiện ích Chrome.
