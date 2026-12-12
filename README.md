# goNom Unicode — v1.4 development / v1.3 Preview

Bộ soạn thảo Hán Nôm Unicode độc lập cho Windows, phát triển trên nền dữ liệu goNom/Rime và lõi kiểm chứng VNI/Telex UniKey. Long Ngo phát triển bản tích hợp C++.

**Trạng thái: Technical CI PASS; nghiệm thu phát hành chính thức BLOCKED.** Đây là bản thử nghiệm chưa ký Authenticode, không phải bản đã được chứng nhận an toàn.

[Trang tải goNom Unicode v1.3](https://xulytiengviet.github.io/goNom/) · [CI v1.3](https://github.com/xulytiengviet/goNom/actions/runs/48938225335)

## v1.4 — tất cả ứng viên một âm

Mở rộng toàn bộ ứng viên trong từ điển offline, phân trang không giới hạn số trang; bỏ trùng Unicode chính xác và giữ IVS. Gợi ý rộng dành cho âm không dấu, tra đúng âm có dấu qua các khóa đã kiểm chứng. Nút đầu/trước/sau/cuối, cuộn chuột, F2 chọn chữ. Ghép cụm nhiều âm vẫn có giới hạn 240 tổ hợp tự sinh. v1.4 cần CI trước khi thay link.

## v1.3 — giao diện Unicode

Noto Sans từ Google Fonts, nhúng riêng trong EXE; chữ Nôm vẫn dùng goNom Han với 10 IVS. DPI PerMonitorV2, cửa sổ co giãn, lưới tự bố trí, A−/A+ đổi cỡ chữ Hán Nôm, giảm vẽ lại khi gõ. v1.3 đã PASS 7/7 job CI; các link tải hiện là v1.3 Preview.

## v1.2 — nâng cấp VNI và khung ứng viên

Ba chế độ: VNI tích hợp, Telex tích hợp (UniKey/EVKey về ABC), Unicode từ UniKey/EVKey (bật VNI hoặc Telex bên ngoài). `bang82` / `bawngf` / `bằng` cùng tra khóa chính xác. Gợi ý rộng cho âm ASCII không dấu như `bang`; không thay thế tra cứu chính xác. Khung ngang 12 mục, mở rộng tối đa 60 mục/trang cho chữ đơn (ít hơn với cụm nhiều chữ để tránh cắt glyph), 1–9 chọn nhanh, Tab ưu tiên chọn số, chuột hoặc Chọn dòng cho mục còn lại. Space nối âm, ưu tiên cụm từ thực trong từ điển; ghép âm tối đa 240 kết hợp khi có dữ liệu, không coi là mục từ được xác nhận. Enter xuất Quốc ngữ. Chưa phải IME toàn hệ thống. Các link bên dưới là v1.3 Preview đã vượt CI kỹ thuật; nghiệm thu phát hành chính thức vẫn BLOCKED.

## Tải bản Preview để kiểm định

Chọn đúng kiến trúc hệ điều hành. Mỗi ZIP chứa một tập tin ứng dụng `goNom.exe` với từ điển, font và icon nhúng sẵn, không cần bộ cài hoặc Administrator. Chỉ dùng cho kiểm định có kiểm soát; không chạy nếu Chrome hoặc Windows cảnh báo.

| Windows | Tải artifact kiểm định | SHA-256 của goNom.exe (không phải ZIP) |
|---|---|---|
| 32-bit (x86) | [Win32 Preview](https://github.com/xulytiengviet/goNom/actions/runs/48938225335/artifacts/16600908138) | `6cc0175f49cffda2a72d49cecf14994d8cac0ae6a885595341cdbb5430e6c86c` |
| 64-bit (x64) | [Win64 Preview](https://github.com/xulytiengviet/goNom/actions/runs/48938225335/artifacts/16600368946) | `d4bf06266b94537aadc3362fcc8ce347bda7ccf7484d04220a6b0e9d1cda5bc2` |

Artifact GitHub Actions cần đăng nhập GitHub và chỉ lưu 3 ngày. Nếu hết hạn, xem [các lần build mới trên main](https://github.com/xulytiengviet/goNom/actions/workflows/gonome.yml?query=branch%3Amain) và kiểm tra báo cáo của đúng lần chạy; không nhầm artifact kiểm định chưa ký với Release chính thức. [Trang Releases](https://github.com/xulytiengviet/goNom/releases) chỉ dành cho bản đủ hồ sơ nghiệm thu.

## Kết quả kiểm định đã xác nhận

[CI run 48938225335](https://github.com/xulytiengviet/goNom/actions/runs/48938225335): 7/7 job thành công, gồm 33.142 bản ghi từ điển, 18.014 mã Unicode cơ sở, 10/10 chuỗi IVS trong font nhúng, kiểm thử VNI/Telex và 12 ứng viên, x86/x64, restricted token và ClamAV (0/2 phát hiện trên đúng hai EXE thử nghiệm). Defender trên hosted runner UNAVAILABLE, chưa quét; Windows sạch và Authenticode chưa hoàn thành. Không vô hiệu hóa bảo vệ hệ thống. Xem [báo cáo trạng thái](https://github.com/xulytiengviet/goNom/actions/runs/48938225335/artifacts/16601561127) và [tiêu chuẩn nghiệm thu](gonome/RELEASE-GATE.md).

## Sử dụng

- Giao diện soạn thảo độc lập, Unicode, VNI/Telex; 12 ứng viên mỗi trang.
- Số 1–9 chọn ứng viên; với VNI, Tab chuyển pha chọn số nếu trùng phím dấu. Enter xuất Quốc ngữ; Space xuất âm và khoảng trắng; trái/phải hoặc +/- đổi trang. Chọn ứng viên 10–12 bằng chuột hoặc nút Chọn dòng.
- Font nhúng goNom Han (Minh Nguyen, Nom Na Tong, Jigmo), không cần cài font. Không phải Hana Pro/Hana KaiTi.
- Chuyển UniKey/EVKey về ABC để tránh xung đột. Không phải bộ gõ TSF toàn hệ thống như UniKey; sao chép văn bản sang ứng dụng đích.
- Xem [hướng dẫn](gonome/HUONG-DAN.md) và [kiểm thử Windows sạch](gonome/audit/CLEAN-WINDOWS-QA.md).

## Nguồn gốc dự án Rime (giữ nguyên)

# rime-ime-han-nom-data

Han Nom Telex schema and dictionary data for Rime (https://rime.im).

An input method for Vietnamese Han Nom.

Improvements based on [Weasel Hannom](https://chinese.com.vn/weasel-hannom.html) by Keepout2010 <Keepout2010@163.com>, with added data by scraping [Wiktionary](https://www.wiktionary.org) and a more accurate Telex schema.

## Features

- The full unconfirmed Telex input remains available to dictionary and phrase lookup while the preedit shows Vietnamese syllable boundaries.
- Valid Telex converts to Vietnamese on Return, including mixed selected Han-Nom and unselected Vietnamese text.
- Upper-case Telex lookup is supported and case is preserved in the Vietnamese output.
- Tone-key placement variants, `dd`/`Đ`, half-width punctuation, and spacing around punctuation are handled.
- Lua modules provide live preedit preview, syllable segmentation, and Enter-key conversion.

## Installation

Use a Rime distribution with Lua support enabled. Copy `hannom-telex.schema.yaml`, `hannom-telex.dict.yaml`, and the `lua/` directory into the Rime user-data directory, keeping the `lua/` subdirectory, then add `hannom-telex` to `schema_list` in `default.custom.yaml` and redeploy.

```yaml
patch:
  schema_list:
    - schema: hannom-telex
```

The schema depends on Rime's `cangjie5` schema for reverse lookup.

## Status

The schema was developed with Squirrel on macOS. Key-by-key behavior and other Rime distributions have not been re-verified for this revision.

## Data sources

- [Chữ Nôm Standard](https://chunom.org/pages/standard/) (general list, including frequency data for common words)
- [Vietnamese Wiktionary](https://vi.wiktionary.org/wiki/) (syllable-oriented data)
- [HVDic](https://hvdic.thivien.net/rad-hv) (stroke-oriented data)
- [Han-Nom Revival Committee standard lookup](https://www.hannom-rcv.org/standard-nom/Lookup-CHNC.html)

The Lua syllable table is generated from the [7,184-syllable Vietnamese frequency list](https://gist.github.com/hieuthi/1f5d80fca871f3642f61f7e3de883f3a).

## Acknowledgements

The original schema and dictionary work is by Mike Vo (武祥明), building on Weasel Hannom by Keepout2010. The changes in this revision were produced with the **GPT-6 Luna** model.

## License

MIT. See [LICENSE](LICENSE).
