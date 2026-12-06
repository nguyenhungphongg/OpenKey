# OpenKey cho Windows - Bản của Nguyễn Hùng Phong

[![GitHub release](https://img.shields.io/github/v/release/nguyenhungphongg/OpenKey.svg)](https://github.com/nguyenhungphongg/OpenKey/releases/latest)

### [⬇ Tải bản mới nhất](https://github.com/nguyenhungphongg/OpenKey/releases/latest)

Bộ gõ tiếng Việt nguồn mở cho **Windows**. Đây là bản tùy chỉnh dựa trên [OpenKey](https://github.com/tuyenvm/OpenKey) của tác giả Mai Vũ Tuyên. Bản này có giao diện mới, cài đặt theo ứng dụng, chế độ game, hỗ trợ dùng chung với bộ gõ tiếng Nhật, và sửa nhiều lỗi.

> Bản này **chỉ hỗ trợ Windows 10 và Windows 11 (64-bit)**. Phiên bản macOS đã được gỡ bỏ khỏi bản này. Nếu cần OpenKey cho macOS, hãy dùng [dự án gốc](https://github.com/tuyenvm/OpenKey).

![Giao diện chính](docs/images/main-light.png "Giao diện chính")

## Có gì mới so với bản gốc

- **Giao diện mới kiểu Windows 11:** thanh bên chia trang, các tùy chọn dạng thẻ với công tắc bật/tắt và giải thích ngắn, ô gán phím tắt dạng nút bấm.
- **Chế độ Sáng / Tối / Theo hệ thống,** áp dụng cho cả thanh tiêu đề và menu.
- **Menu khay mới:** chuột phải vào biểu tượng V/E dưới khay để chuyển Việt/Anh, đổi kiểu gõ, bảng mã, bật/tắt nhanh các tính năng và mở các công cụ.
- **Dùng chung với tiếng Nhật** (tab *Tiếng Nhật*):
  - Tự chuyển sang **E** ngay khi bật bộ gõ tiếng Nhật (Hiragana, Katakana).
  - Tùy chọn **tự bật lại tiếng Việt** khi chuyển về bàn phím ENG hoặc chế độ chữ Latinh.
- **Cài đặt theo ứng dụng** (trang *Ứng dụng*), giống EVKey:
  - Chọn một ứng dụng đang mở (có icon) hoặc file `.exe`, rồi đặt Tiếng Việt Bật/Tắt, bảng mã, kiểu gõ riêng cho ứng dụng đó.
  - Có thể giới hạn theo tiêu đề cửa sổ, dùng `*`, `?` và `;` (ví dụ `*YouTube*`), nên đổi tab trình duyệt cũng được áp dụng.
  - Rời cửa sổ đó thì OpenKey trả lại chế độ gõ trước đó.
- **Chế độ game:** tự nhận ra game toàn màn hình.
  - Tự tắt tiếng Việt khi đang chơi, để W A S D không bị thành ư ă...
  - Tự bật lại khi thoát game.
  - Nếu bạn bật tiếng Việt để chat, phím được gửi theo cách game đọc được.
- **Gõ dấu tự do bật/tắt:** tắt đi thì phải gõ dấu ngay sau nguyên âm (`tooi` ra "tôi", còn `toio` giữ nguyên).
- **Nhập gõ tắt từ EVKey / UniKey:**
  - Tự tìm bảng gõ tắt của EVKey (`evkmacro.txt`) và UniKey (`ukmacro.txt`) trên máy.
  - Cho bạn chọn nguồn muốn nhập, hoặc chọn một file khác.
  - Đọc đúng cả emoji và ký hiệu.
- **Nhãn Admin** trên cửa sổ và menu khay khi OpenKey đang chạy với quyền Admin.
- **Bảng gõ tắt** có ô tìm kiếm.
- **Sửa lỗi:**
  - Phím chuyển Việt/Anh (Ctrl+Space, Alt+Z...) lúc được lúc không.
  - Không gõ được tiếng Việt trên Opera/Chrome/Edge dù biểu tượng đang là V.
  - Đường dẫn chứa dấu cách bị tách sai khi bật *Khởi động cùng Windows* với quyền Admin.
  - Giao diện bị phóng to bất thường khi dùng nhiều màn hình hoặc đổi tỉ lệ màn hình. Bản này hỗ trợ DPI theo từng màn hình.
  - Gõ trong Notepad của Windows 11 bị sai chữ ("Ơi" thành "i", "gì" thành "ìì"). Với Notepad, OpenKey gửi ký tự thẳng vào ô soạn thảo.
  - Sau khi bật/tắt Caps Lock thì không gõ được dấu ("PHONG3"), và "PHỎNG)" bị mất dấu.
  - Dấu nhảy sai chỗ khi gõ thêm nguyên âm lặp lại: "đùuu", "màyy", "gìii", "tựuu" (trước ra "đuùu", "maỳy", "giìi"...).
  - Sau khi xoá rồi gõ lại thì chữ bị lặp ("chứ" thành "chứu").
  - Phím `"` bị gõ thành `|`.
  - Kiểu VNI: gõ số sau chữ bị nhảy chữ, ví dụ "đot87" thành "đoơt", "ăn76" thành "ăân", "phôi87" thành "phôơi".

| Chế độ tối | Menu khay |
|---|---|
| ![Chế độ tối](docs/images/main-dark.png "Chế độ tối") | ![Menu khay](docs/images/tray-flyout.png "Menu khay") |

| Tab Tiếng Nhật | Công cụ chuyển mã |
|---|---|
| ![Tiếng Nhật](docs/images/japanese-tab.png "Tiếng Nhật") | ![Chuyển mã](docs/images/convert-tool.png "Công cụ chuyển mã") |

## Tính năng

**Kiểu gõ:** Telex, VNI, Simple Telex. Bỏ dấu tự do (có thể tắt để bắt buộc gõ dấu ngay sau nguyên âm).

**Bảng mã:** Unicode dựng sẵn, TCVN3 (ABC), VNI Windows, Unicode tổ hợp, Vietnamese locale CP 1258.

**Chính tả**
- Kiểm tra chính tả, tự khôi phục phím với từ sai.
- Cho phép "z w j f" làm phụ âm đầu.
- Tạm tắt chính tả bằng phím Ctrl, tạm tắt OpenKey bằng phím Alt.

**Gõ dấu & viết hoa**
- Đặt dấu kiểu mới (oà, uý) hoặc kiểu cũ (òa, úy).
- Viết hoa chữ cái đầu câu.
- Gõ nhanh: cc=ch, gg=gi, kk=kh, nn=ng, qq=qu, pp=ph, tt=th.
- Gõ tắt phụ âm đầu (f→ph, j→gi, w→qu) và phụ âm cuối (g→ng, h→nh, k→ch).

**Thông minh**
- Loại trừ ứng dụng thông minh: ghi nhớ chế độ Việt/Anh cho từng ứng dụng.
- Tự ghi nhớ bảng mã theo ứng dụng (Photoshop, CAD...).
- Cài đặt theo ứng dụng: tiếng Việt, bảng mã, kiểu gõ riêng cho từng ứng dụng hoặc cửa sổ.
- Chế độ game: tự tắt tiếng Việt trong game toàn màn hình.
- Tự tắt/bật tiếng Việt theo bộ gõ tiếng Nhật.

**Gõ tắt & công cụ**
- Gõ tắt không giới hạn độ dài, nhập/xuất file, nhập từ EVKey/UniKey.
- Gõ tắt cả khi đang ở chế độ tiếng Anh, tự viết hoa theo từ gõ tắt.
- Công cụ chuyển mã: chuyển giữa các bảng mã, đổi chữ hoa/thường, bỏ dấu, có phím tắt chuyển mã nhanh.

**Hệ thống**
- Phím chuyển Việt/Anh tùy chọn, có âm báo.
- Khởi động cùng Windows, chạy với quyền Admin (để gõ được trong game hoặc ứng dụng chạy quyền Admin). Khi đó cửa sổ và menu khay có nhãn **Admin**.
- Sửa lỗi gợi ý trên thanh địa chỉ trình duyệt và Excel, sửa lỗi trên trình duyệt Chromium.
- Hỗ trợ ứng dụng Microsoft Store (Metro).

## Cài đặt

1. Tải `OpenKey64.exe` từ trang [Releases](https://github.com/nguyenhungphongg/OpenKey/releases/latest).
2. Nếu đang dùng bộ gõ khác (UniKey, EVKey, OpenKey cũ...), hãy **thoát hẳn** bộ gõ đó trước. Hai bộ gõ chạy cùng lúc sẽ xung đột với nhau.
3. Chạy `OpenKey64.exe`. Biểu tượng **V** (tiếng Việt) hoặc **E** (tiếng Anh) sẽ hiện dưới khay hệ thống.
   - Bấm vào biểu tượng để chuyển Việt/Anh.
   - Bấm đúp để mở cài đặt.
   - Chuột phải để mở menu nhanh.

Nếu chuyển từ EVKey hoặc UniKey sang, mở *Bảng gõ tắt* → **Nhập từ EVKey / UniKey** để mang theo các từ gõ tắt.

**Về cảnh báo SmartScreen:** file chưa được ký số, nên lần đầu chạy Windows có thể hiện cảnh báo "Windows protected your PC". Chọn **More info → Run anyway**. Toàn bộ mã nguồn được công khai trong repo này.

## Tự build từ mã nguồn

Yêu cầu: **Visual Studio 2022** hoặc **Build Tools for Visual Studio 2022**, có workload *Desktop development with C++* (bộ công cụ v143 và Windows SDK).

- **Bằng Visual Studio:** mở `Sources/OpenKey/win32/OpenKey/OpenKey.sln`, chọn cấu hình `Release | x64`, rồi Build.
- **Bằng dòng lệnh** (Developer Command Prompt):

```bat
msbuild Sources\OpenKey\win32\OpenKey\OpenKey.sln /t:OpenKey /p:Configuration=Release /p:Platform=x64
```

File kết quả: `Sources/OpenKey/win32/OpenKey/x64/Release/OpenKey64.exe`.

Cấu trúc mã nguồn:
- `Sources/OpenKey/engine`: lõi xử lý gõ tiếng Việt, gõ tắt, chuyển mã.
- `Sources/OpenKey/win32/OpenKey/OpenKey`: ứng dụng Windows (bắt phím, giao diện, khay hệ thống).

## Giấy phép

Phát hành theo giấy phép **GPL**, giống dự án gốc. Bạn có thể tự do tải mã nguồn về chỉnh sửa và cải tiến. Nếu tái phân phối bản cải tiến, bạn **phải** công bố mã nguồn và ghi nguồn OpenKey bản gốc.

## Tác giả

- **Tác giả gốc:** Mai Vũ Tuyên. Dự án gốc: [github.com/tuyenvm/OpenKey](https://github.com/tuyenvm/OpenKey), trang chủ: [open-key.org](http://open-key.org), fanpage: [facebook.com/OpenKeyVN](https://www.facebook.com/OpenKeyVN).
- **Bản tùy chỉnh cho Windows:** Nguyễn Hùng Phong, [github.com/nguyenhungphongg/OpenKey](https://github.com/nguyenhungphongg/OpenKey).

Nếu thấy OpenKey hữu ích, bạn có thể ủng hộ tác giả gốc qua [trang ủng hộ](https://tuyenvm.github.io/donate.html).

[Lịch sử thay đổi của bản gốc (Changelog)](CHANGELOG.md)
