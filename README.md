# diffazy — so sánh Text / JSON / XML

<p align="center"><img src="logo.png" width="160" alt="diffazy"></p>

Ứng dụng desktop viết bằng **C++ native + FLTK 1.4**, dùng để so sánh hai đoạn text.
Nếu đầu vào là JSON hoặc XML, app tự format và tự sắp xếp lại thứ tự **trước khi** so
sánh, nên việc đảo key / đảo phần tử **không** bị báo là khác biệt, và việc chèn thêm
một dòng **không** làm lệch toàn bộ các dòng phía sau.

![Giao diện so sánh JSON](docs/screenshot-json.png)

---

## 1. Vấn đề được giải quyết

Các tool diff theo dòng thông thường so sánh `dòng 1 ↔ dòng 1`, `dòng 2 ↔ dòng 2`…
Vì vậy khi tài liệu B chèn thêm một field, mọi dòng sau đó bị coi là khác nhau, kết quả
đọc rất mệt và dễ kết luận sai.

App này xử lý theo 3 lớp:

| Lớp | Việc làm |
|---|---|
| **Chuẩn hoá** | JSON: sort key của object, sort phần tử array. XML: sort attribute, sort sibling. Text: giữ nguyên. |
| **Căn dòng (alignment)** | JSON/XML: đi song song hai cây, khớp theo **đường dẫn key** (`customer.tier`, `/config/server/@port`). Array/ danh sách con khớp theo **nội dung** hoặc theo **khoá định danh** (`id`, `sku`, `name`…). Text: thuật toán Myers (shortest edit script). |
| **Hiển thị** | Hai cột đối chiếu, mỗi dòng tô màu theo loại khác biệt, số dòng thật ở lề trái. |

Có 3 chế độ hiển thị, đổi bằng ô **Chế độ**:

| Chế độ | Kết quả |
|---|---|
| **Giữ định dạng** (mặc định) | Chính tài liệu JSON / XML đã sắp xếp, thụt lề đầy đủ, mỗi phần tử array một dòng. Dòng khác nhau tô màu, hai bên thẳng hàng. |
| **Theo param** | Bảng `key = value` hai cột, mỗi dòng là một đường dẫn cụ thể (`items[KB-01].price`). |
| **Theo dòng** | So từng dòng thô của bản đã format đầy đủ; dùng cho text thuần hoặc khi hai bên khác định dạng. |

Nhờ lớp 2, một field mới chỉ sinh ra **đúng 1 dòng "thêm"**, không kéo theo hàng loạt
dòng "khác" giả tạo.

![Giao diện so sánh XML](docs/screenshot-xml.png)

---

## 2. Tính năng

- **Tự nhận dạng định dạng**: JSON (`{`/`[`), XML (`<`), còn lại là text thuần. Có thể
  ép buộc bằng nút *Định dạng*.
- **Tự format**: JSON pretty-print 2 space, XML xuống dòng theo cây, bỏ comment /
  processing instruction / DOCTYPE, giải mã entity, gộp khoảng trắng thừa.
- **So sánh theo param** (mặc định khi hai bên cùng JSON hoặc cùng XML): khớp theo key,
  không phụ thuộc thứ tự.
- **Giữ nguyên định dạng** (chế độ mặc định): kết quả chính là tài liệu JSON / XML đã
  sắp xếp, giữ nguyên dấu ngoặc và thụt lề, mỗi phần tử array nằm trên một dòng, phần
  khác nhau được tô màu. Nhập JSON thì đọc kết quả bằng mắt như đọc JSON.
- **So sánh theo dòng**: cho text thuần, hoặc khi hai bên khác định dạng. Dùng Myers
  O(ND), có ghép cặp "xoá + thêm" liền nhau thành "khác giá trị".
- **Ghép array thông minh**: nếu các object trong array có field định danh duy nhất
  (`id`, `_id`, `key`, `sku`, `code`, `uuid`, `name`, `slug`, `email`, `ref`) thì ghép
  theo field đó; nếu không thì sort theo nội dung rồi căn bằng LCS. Array cũng được
  **sắp theo field định danh** khi hiển thị, nên danh sách sản phẩm xếp theo `sku`
  chứ không theo thứ tự ngẫu nhiên của nội dung.
- **Màu phân biệt**:
  - 🟥 đỏ — chỉ có ở A (bị xoá)
  - 🟩 xanh — chỉ có ở B (được thêm)
  - 🟨 vàng — có ở cả hai nhưng khác giá trị
  - ⬜ xám — giống nhau
- **Bảng đối chiếu cuộn đồng bộ**, có số dòng gốc, có thanh cuộn ngang riêng.
- **So sánh trực tiếp khi gõ** (debounce 280 ms).
- **Tuỳ chọn**: sort key, sort array, bỏ qua hoa/thường, bỏ qua khoảng trắng, bỏ dòng
  trống, chỉ hiện dòng khác biệt.
- **Tải file** (JSON/XML/TXT…), **hoán đổi A↔B**, **sao chép kết quả** dạng diff có dấu
  `-` / `+` vào clipboard.
- **Nút "Mẫu"** nạp sẵn một cặp JSON để xem thử ngay.

---

## 3. Build

Yêu cầu: **Visual Studio 2022** (MSVC x64) trên Windows. FLTK được build tự động ở lần
đầu tiên (source đã có trong `third_party/`). Mọi script tự dò thư mục project nên clone
về đâu cũng build được.

```bat
build.bat
```

Kết quả: `app\build\diffazy.exe` — chạy trực tiếp, không cần DLL phụ vì FLTK được link
tĩnh; icon và thông tin phiên bản đã nhúng trong file exe.

Build riêng từng phần:

```bat
tools\build_fltk.bat     :: build FLTK static (fltk.lib + fltk_images/png/z/jpeg)
tools\build_app.bat      :: build app (rc + cl + link)
tools\test_engine.bat    :: build + chạy bộ test cho parser/diff (36 test)
tools\make_icons.py      :: sinh lại app/resources/diffazy.ico + logo_png.h từ logo.png
```

---

## 4. Cấu trúc mã nguồn

```
app/src/
  main.cpp        UI chính: toolbar, 2 pane nhập, pane diff, luồng so sánh
  panels.h/.cpp   InputPane (editor có badge) và DiffPane (2 cột + gutter + tô màu)
  widgets.h/.cpp  Btn / Chip / CycleBtn vẽ tay theo theme tối
  theme.h/.cpp    bảng màu, helper vẽ
  normalize.h/.cpp  nhận dạng định dạng + tạo bản canonical
  json.h/.cpp     parser + pretty printer JSON (tự viết, không phụ thuộc thư viện)
  xml.h/.cpp      parser + pretty printer XML
  structdiff.h/.cpp  so sánh cấu trúc JSON/XML (căn theo key, ghép array)
  diff.h/.cpp     Myers diff cho text + tiện ích soạn script
  util.h/.cpp     string helpers (natural sort, chuẩn hoá, đọc file)
app/resources/
  diffazy.rc      icon + VERSIONINFO nhúng vào exe
  diffazy.ico     icon đa kích thước (16 → 256) sinh từ logo.png
  resource.h      ID dùng chung cho .rc và code
app/tests/
  test_engine.cpp 36 test: parse, format, căn dòng, chèn array, XML, BOM, lỗi…
```

### Ghi chú kỹ thuật

- Tô nền từng dòng dùng `Fl_Text_Display::Style_Table_Entry` với `ATTR_BGCOLOR_EXT`
  của FLTK 1.4, nên vẫn giữ được chọn text / copy / cuộn ngang của widget gốc.
- Bốn widget (gutter + nội dung, mỗi bên một cặp) được đồng bộ vị trí cuộn bằng một
  timer 60 ms, nhờ đó hai cột luôn thẳng hàng kể cả khi cuộn bằng chuột hay bàn phím.
- Myers diff lưu "trace" theo dải chéo `[-d-1, d+1]` nên bộ nhớ là O(D²) thay vì
  O(D·(N+M)); quá 2500 phép sửa thì tự lùi về ghép cặp theo vị trí.
- Chế độ **Giữ định dạng** dùng `jsonx::prettyDiff()`, một biến thể của pretty printer:
  object/array nào có dạng compact vừa trong `docWidth` cột thì in trên một dòng. Nhờ đó
  một phần tử array = một dòng, chèn thêm phần tử chỉ tốn đúng 1 dòng mỗi bên. `docWidth`
  được tính từ bề rộng cột thật của pane diff nên layout bám theo kích thước cửa sổ.
- `InputPane` và `DiffPane` tự vẽ nền/thẻ nên **phải tôn trọng `damage()`**: chỉ vẽ lại
  nền khi `damage() & ~FL_DAMAGE_CHILD`. Khi một widget con bị damage, FLTK chỉ gắn
  `FL_DAMAGE_CHILD` cho các widget cha và `Fl_Group::draw_children()` sau đó chỉ gọi
  `update_child()` cho đúng widget con đó; `Fl_Text_Display::draw()` với cờ
  `FL_DAMAGE_CHILD` không vẽ lại nền lẫn chữ. Nếu pane cứ vẽ đè nền lên vùng editor trong
  lần repaint đó thì nội dung bị xoá và **không có gì vẽ lại** → mất chữ.
- `--snapshot <file.bmp> [a] [b]` là chế độ phụ (dùng để chụp ảnh kiểm tra giao diện),
  không ảnh hưởng chế độ chạy bình thường. Kèm thêm `--mode 0|1|2` để chọn chế độ hiển
  thị, `--hover/--click/--drag/--sweep` để mô phỏng chuột (cần phiên desktop tương tác),
  `--burst` để chụp một chuỗi frame, và `--damage-child` / `--damage-child-diff` để tái
  hiện đúng trạng thái `FL_DAMAGE_CHILD` nói trên (regression test cho lỗi mất chữ).

---

## 5. Phím tắt / thao tác

| Thao tác | Cách dùng |
|---|---|
| So sánh lại | nút **So sánh** (hoặc chỉ cần gõ, app tự so sánh) |
| Đổi chiều so sánh | nút **Hoán đổi** |
| Xoá cả hai ô | nút **Xoá** |
| Nạp dữ liệu mẫu | nút **Mẫu** |
| Copy kết quả | nút **Sao chép** |
| Chọn vùng text | kéo chuột trong ô nhập hoặc trong bảng diff |
