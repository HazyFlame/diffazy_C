// main.cpp - Diff tool: compare two texts, JSON or XML documents.
#include <FL/Fl.H>
#include <FL/Fl_Box.H>
#include <FL/Fl_Double_Window.H>
#include <FL/Fl_Group.H>
#include <FL/Fl_Native_File_Chooser.H>
#include <FL/Fl_PNG_Image.H>
#include <FL/Fl_Tile.H>
#include <FL/fl_ask.H>
#include <FL/fl_draw.H>
#include <FL/platform.H>

#include <chrono>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

#include "diff.h"
#include "logo_png.h"
#include "normalize.h"
#include "panels.h"
#include "resource.h"
#include "structdiff.h"
#include "theme.h"
#include "util.h"
#include "widgets.h"

namespace {

const int WIN_W = 1360;
const int WIN_H = 880;
const int TOOL_H = 96;
const int STATUS_H = 28;
const int INPUT_H = 250;

// ------------------------------------------------------------------ chrome
class Toolbar : public Fl_Group {
public:
    Toolbar(int x, int y, int w, int h) : Fl_Group(x, y, w, h) {
        box(FL_NO_BOX);
        logo_ = new Fl_PNG_Image("diffazy", kLogoPng, int(kLogoPngLen));
    }
    ~Toolbar() override { delete logo_; }
    void draw() override {
        fl_rectf(x(), y(), w(), h(), th::panel);
        fl_color(th::border);
        fl_rectf(x(), y() + h() - 1, w(), 1);

        // brand mark - the embedded PNG is generated at exactly this size by
        // tools/make_icons.py, so it is blitted 1:1 and never resampled.
        if (logo_ && logo_->w() > 0) logo_->draw(x() + 22, y() + 12);
        th::label("diffazy", x() + 60, y() + 8, 240, 26, FL_ALIGN_LEFT | FL_ALIGN_INSIDE, th::text,
                  FL_HELVETICA, 18);
        th::label("So sánh Text · JSON · XML — tự format, tự sắp xếp, không lệch dòng", x() + 60,
                  y() + 31, 560, 18, FL_ALIGN_LEFT | FL_ALIGN_INSIDE, th::textFaint, FL_HELVETICA, 11);
        Fl_Group::draw();
    }

private:
    Fl_PNG_Image* logo_ = nullptr;
};

class StatusBar : public Fl_Box {
public:
    StatusBar(int x, int y, int w, int h) : Fl_Box(x, y, w, h) { box(FL_NO_BOX); }
    void setLeft(const std::string& s) {
        left_ = s;
        redraw();
    }
    void setRight(const std::string& s) {
        right_ = s;
        redraw();
    }
    void draw() override {
        fl_rectf(x(), y(), w(), h(), th::panel);
        fl_color(th::border);
        fl_rectf(x(), y(), w(), 1);
        th::label(left_.c_str(), x() + 22, y() + 1, w() / 2, h() - 1, FL_ALIGN_LEFT | FL_ALIGN_INSIDE,
                  th::textDim, FL_HELVETICA, 11);
        th::label(right_.c_str(), x() + w() / 2, y() + 1, w() / 2 - 22, h() - 1,
                  FL_ALIGN_RIGHT | FL_ALIGN_INSIDE, th::textFaint, FL_HELVETICA, 11);
    }

private:
    std::string left_, right_;
};

// ---------------------------------------------------------------- the app
class App {
public:
    App();
    void run();
    void compare();
    void loadSample();
    void setInputs(const std::string& a, const std::string& b);
    void setMode(int m);  // dev harness: 0 giữ định dạng, 1 theo param, 2 theo dòng
    Fl_Window* window() const { return win_; }

private:
    void buildUi();
    void loadFile(bool intoA);
    void swapSides();
    void clearAll();
    void copyResult();
    std::string statLine() const;

    Fl_Double_Window* win_ = nullptr;
    InputPane* inA_ = nullptr;
    InputPane* inB_ = nullptr;
    DiffPane* diff_ = nullptr;
    StatusBar* status_ = nullptr;

    Btn* btnCompare_ = nullptr;
    Btn* btnSwap_ = nullptr;
    Btn* btnClear_ = nullptr;
    Btn* btnLoadA_ = nullptr;
    Btn* btnLoadB_ = nullptr;
    Btn* btnCopy_ = nullptr;
    Btn* btnSample_ = nullptr;

    Chip* chkSortKeys_ = nullptr;
    Chip* chkSortArrays_ = nullptr;
    Chip* chkIgnoreCase_ = nullptr;
    Chip* chkIgnoreSpace_ = nullptr;
    Chip* chkIgnoreBlank_ = nullptr;
    Chip* chkDiffOnly_ = nullptr;

    CycleBtn* cycFormat_ = nullptr;
    CycleBtn* cycMode_ = nullptr;

    cmp::Options opt_;
    int mode_ = 0;  // 0 = giữ định dạng, 1 = theo param, 2 = theo dòng
    std::string lastElapsed_;
};

App* g_app = nullptr;

void debounceCb(void*) { g_app->compare(); }

void onEditorChange(int, int, int, int, const char*, void*) {
    Fl::remove_timeout(debounceCb);
    Fl::add_timeout(0.28, debounceCb);
}

App::App() {
    g_app = this;
    buildUi();
    compare();
}

void App::buildUi() {
    win_ = new Fl_Double_Window(WIN_W, WIN_H, "diffazy — So sánh Text / JSON / XML");
    win_->color(th::bg);
#ifdef _WIN32
    // Same icon as the one compiled into the executable by diffazy.rc.
    if (HICON ico = (HICON)LoadIcon(GetModuleHandle(nullptr), MAKEINTRESOURCE(IDI_APPICON))) {
        win_->icon((const void*)ico);
    }
#endif

    auto* tool = new Toolbar(0, 0, WIN_W, TOOL_H);
    // second row controls are placed after the buttons below
    tool->end();

    // ---- row 1 buttons (right aligned)
    int bw = 0;
    struct Spec {
        const char* text;
        int w;
    };
    Spec specs[7] = {{"Mẫu", 62},      {"Tải A…", 76}, {"Tải B…", 76}, {"Hoán đổi", 90},
                     {"Xoá", 58},      {"Sao chép", 92}, {"So sánh", 96}};
    for (int i = 0; i < 7; ++i) bw += specs[i].w;
    bw += 6 * 8;
    int bx = WIN_W - 22 - bw;
    int by = 11;
    const int bh = 30;
    Btn** slots[7] = {&btnSample_, &btnLoadA_, &btnLoadB_, &btnSwap_,
                      &btnClear_,  &btnCopy_,  &btnCompare_};
    for (int i = 0; i < 7; ++i) {
        Btn* b = new Btn(bx, by, specs[i].w, bh, specs[i].text);
        b->labelsize(12);
        *slots[i] = b;
        bx += specs[i].w + 8;
    }
    btnCompare_->primary(true);

    // ---- row 2: format + mode + options
    int ry = 56;
    const int rh = 28;
    th::label("Định dạng", 22, ry, 66, rh, FL_ALIGN_LEFT | FL_ALIGN_INSIDE, th::textDim, FL_HELVETICA,
              11);
    cycFormat_ = new CycleBtn(92, ry, 158, rh, "Tự động");
    cycFormat_->addOption("Tự động");
    cycFormat_->addOption("JSON");
    cycFormat_->addOption("XML");
    cycFormat_->addOption("Văn bản");

    th::label("Chế độ", 266, ry, 54, rh, FL_ALIGN_LEFT | FL_ALIGN_INSIDE, th::textDim, FL_HELVETICA,
              11);
    cycMode_ = new CycleBtn(324, ry, 172, rh, "Giữ định dạng");
    cycMode_->addOption("Giữ định dạng");
    cycMode_->addOption("Theo param");
    cycMode_->addOption("Theo dòng");

    int cxp = 512;
    const int chh = 28;
    chkSortKeys_ = new Chip(cxp, ry, 82, chh, "Sort key");
    chkSortKeys_->value(1);
    cxp += 90;
    chkSortArrays_ = new Chip(cxp, ry, 92, chh, "Sort array");
    chkSortArrays_->value(1);
    cxp += 100;
    chkIgnoreCase_ = new Chip(cxp, ry, 148, chh, "Bỏ qua hoa/thường");
    cxp += 156;
    chkIgnoreSpace_ = new Chip(cxp, ry, 152, chh, "Bỏ qua khoảng trắng");
    cxp += 160;
    chkIgnoreBlank_ = new Chip(cxp, ry, 118, chh, "Bỏ dòng trống");
    cxp += 126;
    chkDiffOnly_ = new Chip(cxp, ry, 122, chh, "Chỉ khác biệt");

    // ---- main split
    int mainY = TOOL_H;
    int mainH = WIN_H - TOOL_H - STATUS_H;
    auto* tile = new Fl_Tile(0, mainY, WIN_W, mainH);
    tile->box(FL_NO_BOX);

    auto* inputTile = new Fl_Tile(0, mainY, WIN_W, INPUT_H);
    inputTile->box(FL_NO_BOX);
    inA_ = new InputPane(0, mainY, WIN_W / 2, INPUT_H, "A — bản gốc");
    inB_ = new InputPane(WIN_W / 2, mainY, WIN_W / 2, INPUT_H, "B — bản so sánh");
    inputTile->end();

    diff_ = new DiffPane(0, mainY + INPUT_H, WIN_W, mainH - INPUT_H);
    tile->end();

    status_ = new StatusBar(0, WIN_H - STATUS_H, WIN_W, STATUS_H);
    win_->end();
    win_->resizable(tile);
    win_->size_range(980, 620);

    inA_->editor()->buffer()->add_modify_callback(onEditorChange, nullptr);
    inB_->editor()->buffer()->add_modify_callback(onEditorChange, nullptr);

    btnCompare_->callback([](Fl_Widget*, void*) { g_app->compare(); });
    btnSwap_->callback([](Fl_Widget*, void*) { g_app->swapSides(); });
    btnClear_->callback([](Fl_Widget*, void*) { g_app->clearAll(); });
    btnLoadA_->callback([](Fl_Widget*, void*) { g_app->loadFile(true); });
    btnLoadB_->callback([](Fl_Widget*, void*) { g_app->loadFile(false); });
    btnCopy_->callback([](Fl_Widget*, void*) { g_app->copyResult(); });
    btnSample_->callback([](Fl_Widget*, void*) { g_app->loadSample(); });

    Chip* chips[6] = {chkSortKeys_,  chkSortArrays_, chkIgnoreCase_,
                      chkIgnoreSpace_, chkIgnoreBlank_, chkDiffOnly_};
    for (int i = 0; i < 6; ++i) chips[i]->callback([](Fl_Widget*, void*) { g_app->compare(); });

    cycFormat_->onChange = [](int) { g_app->compare(); };
    cycMode_->onChange = [](int) { g_app->compare(); };
}

void App::swapSides() {
    std::string a = inA_->editor()->buffer()->text();
    std::string b = inB_->editor()->buffer()->text();
    inA_->editor()->buffer()->text(b.c_str());
    inB_->editor()->buffer()->text(a.c_str());
    compare();
}

void App::clearAll() {
    inA_->editor()->buffer()->text("");
    inB_->editor()->buffer()->text("");
    compare();
}

void App::loadFile(bool intoA) {
    Fl_Native_File_Chooser fc;
    fc.title(intoA ? "Chọn file cho A" : "Chọn file cho B");
    fc.type(Fl_Native_File_Chooser::BROWSE_FILE);
    fc.filter("Văn bản\t*.{txt,json,xml,log,csv,ini,yaml,yml}\nTất cả\t*");
    if (fc.show() != 0) return;
    bool ok = false;
    std::string data = util::readFile(fc.filename(), ok);
    if (!ok) {
        fl_alert("Không đọc được file:\n%s", fc.filename());
        return;
    }
    if (intoA) inA_->editor()->buffer()->text(data.c_str());
    else inB_->editor()->buffer()->text(data.c_str());
    compare();
}

void App::setInputs(const std::string& a, const std::string& b) {
    inA_->editor()->buffer()->text(a.c_str());
    inB_->editor()->buffer()->text(b.c_str());
    compare();
}

void App::setMode(int m) {
    cycMode_->setIndex(m);
    compare();
}

void App::copyResult() {
    std::string txt = diff_->plain();
    if (txt.empty()) {
        status_->setLeft("Không có nội dung để sao chép");
        return;
    }
    Fl::copy(txt.c_str(), int(txt.size()), 1);
    status_->setLeft("Đã sao chép kết quả so sánh vào clipboard");
}

void App::loadSample() {
    static const char* A = R"({
  "orderId": "A-1001",
  "customer": { "name": "Nguyen Van An", "email": "an@example.com", "tier": "gold" },
  "items": [
    { "sku": "KB-01", "qty": 2, "price": 450000 },
    { "sku": "MS-02", "qty": 1, "price": 320000 }
  ],
  "total": 1220000,
  "paid": true
})";
    static const char* B = R"({
  "total": 1790000,
  "paid": true,
  "orderId": "A-1001",
  "customer": { "email": "an@example.com", "name": "Nguyen Van An", "tier": "silver" },
  "items": [
    { "sku": "MS-02", "qty": 1, "price": 320000 },
    { "sku": "KB-01", "qty": 3, "price": 450000 },
    { "sku": "HD-03", "qty": 1, "price": 210000 }
  ]
})";
    inA_->editor()->buffer()->text(A);
    inB_->editor()->buffer()->text(B);
    compare();
}

void App::compare() {
    auto t0 = std::chrono::high_resolution_clock::now();

    opt_.sortKeys = chkSortKeys_->value() != 0;
    opt_.sortArrays = chkSortArrays_->value() != 0;
    opt_.ignoreCase = chkIgnoreCase_->value() != 0;
    opt_.ignoreSpace = chkIgnoreSpace_->value() != 0;
    opt_.ignoreBlank = chkIgnoreBlank_->value() != 0;
    switch (cycFormat_->index()) {
        case 1: opt_.forced = 1; break;
        case 2: opt_.forced = 2; break;
        case 3: opt_.forced = 3; break;
        default: opt_.forced = 0; break;
    }
    mode_ = cycMode_->index();  // 0 = giữ định dạng, 1 = theo param, 2 = theo dòng

    // Column budget for the format-preserving layout: one column of the diff
    // pane, minus the gutter, in 13 px Consolas characters (~8 px each).
    opt_.docWidth = (diff_->w() / 2 - 70) / 8;
    if (opt_.docWidth < 40) opt_.docWidth = 40;
    if (opt_.docWidth > 120) opt_.docWidth = 120;

    std::string ta = inA_->editor()->buffer()->text();
    std::string tb = inB_->editor()->buffer()->text();

    cmp::Doc da = cmp::build(ta, opt_);
    cmp::Doc db = cmp::build(tb, opt_);

    char buf[160];
    if (da.lines.empty()) std::snprintf(buf, sizeof(buf), "%s", cmp::formatName(da.format));
    else std::snprintf(buf, sizeof(buf), "%s · %d dòng", cmp::formatName(da.format), int(da.lines.size()));
    inA_->setBadge(buf, !da.warning.empty());
    if (db.lines.empty()) std::snprintf(buf, sizeof(buf), "%s", cmp::formatName(db.format));
    else std::snprintf(buf, sizeof(buf), "%s · %d dòng", cmp::formatName(db.format), int(db.lines.size()));
    inB_->setBadge(buf, !db.warning.empty());

    std::vector<ViewRow> view;
    std::string note;
    int same = 0, added = 0, removed = 0, changed = 0;
    bool structuredView = false;

    const bool canParam = da.structured && db.structured &&
                          ((da.format == cmp::Format::Json && db.format == cmp::Format::Json) ||
                           (da.format == cmp::Format::Xml && db.format == cmp::Format::Xml));
    const bool bothEmpty = da.lines.empty() && db.lines.empty();

    // Turns a line alignment into view rows; mapX maps a filtered line index
    // back to the real document line number.
    auto alignRows = [&](const std::vector<std::string>& la, const std::vector<std::string>& lb,
                         const std::vector<int>& mapA, const std::vector<int>& mapB) {
        diff::Options dop;
        dop.ignoreCase = opt_.ignoreCase;
        dop.ignoreSpace = opt_.ignoreSpace;
        diff::Result r = diff::alignByLine(la, lb, dop);
        same = r.same;
        added = r.added;
        removed = r.removed;
        changed = r.changed;
        view.reserve(r.rows.size());
        for (size_t i = 0; i < r.rows.size(); ++i) {
            ViewRow v;
            v.kind = r.rows[i].kind;
            if (r.rows[i].a >= 0) {
                v.hasA = true;
                v.aVal = la[size_t(r.rows[i].a)];
                v.aLine = mapA[size_t(r.rows[i].a)];
            }
            if (r.rows[i].b >= 0) {
                v.hasB = true;
                v.bVal = lb[size_t(r.rows[i].b)];
                v.bLine = mapB[size_t(r.rows[i].b)];
            }
            view.push_back(v);
        }
    };

    auto identityMap = [](size_t n) {
        std::vector<int> m;
        m.reserve(n);
        for (size_t i = 0; i < n; ++i) m.push_back(int(i) + 1);
        return m;
    };

    if (mode_ == 0 && canParam) {
        // Format-preserving view: the document itself, keys and array elements
        // already in the sorted order, one array element per line so that an
        // inserted element costs exactly one line on each side.
        alignRows(da.docLines, db.docLines, identityMap(da.docLines.size()),
                  identityMap(db.docLines.size()));
    } else if (mode_ == 1 && canParam) {
        structuredView = true;
        sdiff::Options so;
        so.sortKeys = opt_.sortKeys;
        so.sortArrays = opt_.sortArrays;
        so.ignoreCase = opt_.ignoreCase;
        so.ignoreSpace = opt_.ignoreSpace;
        sdiff::Result r = (da.format == cmp::Format::Json) ? sdiff::diffJson(da.json, db.json, so)
                                                           : sdiff::diffXml(da.xml, db.xml, so);
        same = r.same;
        added = r.added;
        removed = r.removed;
        changed = r.changed;
        view.reserve(r.rows.size());
        for (size_t i = 0; i < r.rows.size(); ++i) {
            ViewRow v;
            v.kind = r.rows[i].kind;
            v.hasA = r.rows[i].hasA;
            v.hasB = r.rows[i].hasB;
            v.key = r.rows[i].key;
            v.aVal = r.rows[i].aVal;
            v.bVal = r.rows[i].bVal;
            view.push_back(v);
        }
    } else {
        // line mode
        std::vector<std::string> la = da.lines;
        std::vector<std::string> lb = db.lines;
        std::vector<int> mapA, mapB;
        if (opt_.ignoreBlank) {
            std::vector<std::string> fa, fb;
            for (size_t i = 0; i < la.size(); ++i) {
                if (!util::trim(la[i]).empty()) {
                    fa.push_back(la[i]);
                    mapA.push_back(int(i) + 1);
                }
            }
            for (size_t i = 0; i < lb.size(); ++i) {
                if (!util::trim(lb[i]).empty()) {
                    fb.push_back(lb[i]);
                    mapB.push_back(int(i) + 1);
                }
            }
            la.swap(fa);
            lb.swap(fb);
        } else {
            mapA = identityMap(la.size());
            mapB = identityMap(lb.size());
        }
        alignRows(la, lb, mapA, mapB);
        // Only worth flagging when the two sides really are different formats;
        // for two plain text files "by line" is the expected result.
        if (mode_ == 0 && !bothEmpty && da.format != db.format)
            note = "Khác định dạng → so sánh theo dòng";
    }

    if (!da.warning.empty()) note = da.warning;
    else if (!db.warning.empty()) note = db.warning;

    if (chkDiffOnly_->value() != 0) {
        std::vector<ViewRow> only;
        only.reserve(view.size());
        for (size_t i = 0; i < view.size(); ++i) {
            if (view[i].kind != diff::Kind::Same) only.push_back(view[i]);
        }
        view.swap(only);
    }

    diff_->setRows(view, structuredView);
    diff_->setStats(same, added, removed, changed);
    diff_->setNote(note);

    auto t1 = std::chrono::high_resolution_clock::now();
    double ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
    std::snprintf(buf, sizeof(buf), "%.1f ms", ms);
    lastElapsed_ = buf;

    std::string right = std::string("A: ") + std::to_string(da.lines.size()) + " dòng   ·   B: " +
                        std::to_string(db.lines.size()) + " dòng   ·   " + lastElapsed_;
    status_->setRight(right);
    if (ta.empty() && tb.empty()) {
        status_->setLeft("Dán hoặc tải nội dung vào hai ô phía trên để bắt đầu");
    } else if (mode_ == 0 && canParam) {
        status_->setLeft(std::string("Giữ nguyên định dạng ") + cmp::formatName(da.format) +
                         " đã sắp xếp — thứ tự key/array không ảnh hưởng kết quả");
    } else if (structuredView) {
        status_->setLeft("So sánh theo param — thứ tự key/array không ảnh hưởng kết quả");
    } else {
        status_->setLeft("So sánh theo dòng");
    }
}

void App::run() {
    win_->show();
    Fl::run();
}

// Dev helper: renders the window to a 24bpp BMP so the layout can be
// inspected without any screenshot tooling. Triggered by `--snapshot <file>`.
#ifdef _WIN32
bool captureToBmp(HWND hwnd, const char* path, bool foreground = true) {
    if (!hwnd) return false;
    if (foreground) {
        SetForegroundWindow(hwnd);
        Sleep(150);
    }
    RECT rc;
    if (!GetWindowRect(hwnd, &rc)) return false;
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;
    if (w <= 0 || h <= 0) return false;

    HDC screen = GetDC(nullptr);
    HDC mem = CreateCompatibleDC(screen);
    HBITMAP bmp = CreateCompatibleBitmap(screen, w, h);
    HGDIOBJ old = SelectObject(mem, bmp);
    // PrintWindow also works when the window is partially covered.
    if (!PrintWindow(hwnd, mem, PW_RENDERFULLCONTENT)) {
        BitBlt(mem, 0, 0, w, h, screen, rc.left, rc.top, SRCCOPY);
    }

    BITMAPINFOHEADER bi;
    std::memset(&bi, 0, sizeof(bi));
    bi.biSize = sizeof(bi);
    bi.biWidth = w;
    bi.biHeight = -h;
    bi.biPlanes = 1;
    bi.biBitCount = 24;
    bi.biCompression = BI_RGB;
    int rowBytes = ((w * 3 + 3) / 4) * 4;
    bi.biSizeImage = DWORD(rowBytes) * DWORD(h);
    std::vector<unsigned char> px(size_t(rowBytes) * size_t(h));
    GetDIBits(mem, bmp, 0, UINT(h), px.data(), reinterpret_cast<BITMAPINFO*>(&bi), DIB_RGB_COLORS);

    SelectObject(mem, old);
    DeleteObject(bmp);
    DeleteDC(mem);
    ReleaseDC(nullptr, screen);

    BITMAPFILEHEADER fh;
    std::memset(&fh, 0, sizeof(fh));
    fh.bfType = 0x4D42;
    fh.bfOffBits = sizeof(fh) + sizeof(bi);
    fh.bfSize = fh.bfOffBits + bi.biSizeImage;
    FILE* f = std::fopen(path, "wb");
    if (!f) return false;
    std::fwrite(&fh, sizeof(fh), 1, f);
    std::fwrite(&bi, sizeof(bi), 1, f);
    std::fwrite(px.data(), 1, px.size(), f);
    std::fclose(f);
    return true;
}
#endif

// Depth-first search for the first text editor in a widget tree.
Fl_Text_Editor* findEditor(Fl_Group* g) {
    if (!g) return nullptr;
    for (int i = 0; i < g->children(); ++i) {
        Fl_Widget* c = g->child(i);
        if (auto* e = dynamic_cast<Fl_Text_Editor*>(c)) return e;
        if (auto* gg = dynamic_cast<Fl_Group*>(c)) {
            if (Fl_Text_Editor* e = findEditor(gg)) return e;
        }
    }
    return nullptr;
}

// Collects read-only text displays (the diff views), skipping the editors.
void collectDisplays(Fl_Group* g, std::vector<Fl_Text_Display*>& out) {
    if (!g) return;
    for (int i = 0; i < g->children(); ++i) {
        Fl_Widget* c = g->child(i);
        if (dynamic_cast<Fl_Text_Editor*>(c)) continue;
        if (auto* d = dynamic_cast<Fl_Text_Display*>(c)) {
            out.push_back(d);
            continue;
        }
        if (auto* gg = dynamic_cast<Fl_Group*>(c)) collectDisplays(gg, out);
    }
}

}  // namespace

int main(int argc, char** argv) {
    th::init();
    // FLTK resamples RGB images with nearest neighbour by default, which tears
    // the small brand mark apart at non-integer scales (e.g. a 150% display).
    Fl_Image::RGB_scaling(FL_RGB_SCALING_BILINEAR);
    Fl_Image::scaling_algorithm(FL_RGB_SCALING_BILINEAR);
    App app;
#ifdef _WIN32
    if (argc >= 3 && std::string(argv[1]) == "--snapshot") {
        if (argc >= 5 && std::string(argv[3]) != "--hover") {
            bool ok1 = false, ok2 = false;
            std::string a = util::readFile(argv[3], ok1);
            std::string b = util::readFile(argv[4], ok2);
            if (ok1 && ok2) app.setInputs(a, b);
            else app.loadSample();
        } else {
            app.loadSample();
        }
        app.window()->show();
        for (int i = 0; i < 40; ++i) Fl::wait(0.05);
        HWND hwnd = fl_xid(app.window());
        SetForegroundWindow(hwnd);
        Sleep(120);
        // Input simulation and repaint probes, all coordinates in window client
        // space. Only used by the developer harness, never by normal runs:
        //   --hover <x> <y>          park the pointer there
        //   --click <x> <y>          click there (focuses an editor)
        //   --drag  <x1> <y1> <x2> <y2>   press, drag, release
        //   --sweep <x1> <y1> <x2> <y2>   move the pointer along a path
        //   --wait <ms>              keep pumping the event loop afterwards
        //   --damage-child           damage an editor with FL_DAMAGE_CHILD only
        //   --damage-child-diff      same for a diff code view
        //   --burst <prefix> <n> <ms>     capture n frames, prefix00.bmp…
        int hx = -1, hy = -1, cx = -1, cy = -1, waitMs = 0;
        int sx1 = -1, sy1 = -1, sx2 = -1, sy2 = -1;
        int dx1 = -1, dy1 = -1, dx2 = -1, dy2 = -1;
        bool wipeTest = false;
        bool wipeDiff = false;
        int wantMode = -1;
        for (int i = 3; i < argc; ++i) {
            std::string a = argv[i];
            if (a == "--hover" && i + 2 < argc) {
                hx = std::atoi(argv[i + 1]);
                hy = std::atoi(argv[i + 2]);
                i += 2;
            } else if (a == "--click" && i + 2 < argc) {
                cx = std::atoi(argv[i + 1]);
                cy = std::atoi(argv[i + 2]);
                i += 2;
            } else if (a == "--sweep" && i + 4 < argc) {
                sx1 = std::atoi(argv[i + 1]);
                sy1 = std::atoi(argv[i + 2]);
                sx2 = std::atoi(argv[i + 3]);
                sy2 = std::atoi(argv[i + 4]);
                i += 4;
            } else if (a == "--drag" && i + 4 < argc) {
                dx1 = std::atoi(argv[i + 1]);
                dy1 = std::atoi(argv[i + 2]);
                dx2 = std::atoi(argv[i + 3]);
                dy2 = std::atoi(argv[i + 4]);
                i += 4;
            } else if (a == "--wait" && i + 1 < argc) {
                waitMs = std::atoi(argv[i + 1]);
                ++i;
            } else if (a == "--damage-child") {
                wipeTest = true;
            } else if (a == "--damage-child-diff") {
                wipeDiff = true;
            } else if (a == "--mode" && i + 1 < argc) {
                wantMode = std::atoi(argv[i + 1]);
                ++i;
            }
        }
        auto warp = [hwnd](int px, int py) {
            POINT p;
            p.x = px;
            p.y = py;
            ClientToScreen(hwnd, &p);
            SetCursorPos(p.x, p.y);
        };
        if (dx1 >= 0) {
            warp(dx1, dy1);
            for (int i = 0; i < 6; ++i) Fl::wait(0.02);
            mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0);
            for (int i = 0; i < 3; ++i) Fl::wait(0.02);
            const int steps = 40;
            for (int i = 1; i <= steps; ++i) {
                warp(dx1 + (dx2 - dx1) * i / steps, dy1 + (dy2 - dy1) * i / steps);
                Fl::wait(0.012);
            }
            for (int i = 0; i < 3; ++i) Fl::wait(0.02);
            mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
        } else if (cx >= 0 && cy >= 0) {
            warp(cx, cy);
            for (int i = 0; i < 6; ++i) Fl::wait(0.02);
            mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0);
            for (int i = 0; i < 3; ++i) Fl::wait(0.02);
            mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
        } else if (sx1 >= 0) {
            const int steps = 60;
            for (int i = 0; i <= steps; ++i) {
                warp(sx1 + (sx2 - sx1) * i / steps, sy1 + (sy2 - sy1) * i / steps);
                Fl::wait(0.012);
            }
        } else if (hx >= 0 && hy >= 0) {
            warp(hx, hy);
        }
        int spin = waitMs > 0 ? waitMs / 20 : 30;
        for (int i = 0; i < spin; ++i) Fl::wait(0.02);

        if (wantMode >= 0) {
            app.setMode(wantMode);
            for (int i = 0; i < 10; ++i) Fl::wait(0.02);
        }

        // Force the state a damaged scrollbar creates: the editor itself only
        // carries FL_DAMAGE_CHILD, so Fl_Text_Display::draw() repaints neither
        // its background nor its text. The panes must survive this untouched.
        if (wipeTest) {
            if (Fl_Text_Editor* e = findEditor(app.window())) e->damage(FL_DAMAGE_CHILD);
            Fl::flush();
            for (int i = 0; i < 10; ++i) Fl::wait(0.02);
        }
        if (wipeDiff) {
            std::vector<Fl_Text_Display*> d;
            collectDisplays(app.window(), d);
            if (d.size() > 1) d[1]->damage(FL_DAMAGE_CHILD);
            Fl::flush();
            for (int i = 0; i < 10; ++i) Fl::wait(0.02);
        }

        // --burst <prefix> <count> <intervalMs>: capture a frame sequence so a
        // transient repaint glitch can be caught in the act.
        std::string prefix;
        int burst = 0, interval = 40;
        for (int i = 3; i < argc; ++i) {
            if (std::string(argv[i]) == "--burst" && i + 3 < argc) {
                prefix = argv[i + 1];
                burst = std::atoi(argv[i + 2]);
                interval = std::atoi(argv[i + 3]);
                i += 3;
            }
        }
        if (burst > 0) {
            for (int i = 0; i < burst; ++i) {
                Fl::flush();
                char name[512];
                std::snprintf(name, sizeof(name), "%s%02d.bmp", prefix.c_str(), i);
                captureToBmp(hwnd, name, false);
                Fl::wait(interval / 1000.0);
            }
            return 0;
        }

        Fl::flush();
        return captureToBmp(fl_xid(app.window()), argv[2]) ? 0 : 1;
    }
#endif
    app.run();
    return 0;
}
