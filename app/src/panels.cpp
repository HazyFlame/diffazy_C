#include "panels.h"

#include <FL/Fl.H>
#include <FL/fl_draw.H>

#include <algorithm>
#include <cstdio>
#include <cstdlib>

#include "theme.h"

namespace {
const int MONO_SIZE = 13;

// Opt-in repaint tracing (set DIFFAZY_TRACE=<path>): records the damage bits
// each custom-painted group sees when it is asked to draw. Invaluable when a
// partial repaint wipes child content.
FILE* traceFile() {
    static FILE* f = nullptr;
    static bool tried = false;
    if (!tried) {
        tried = true;
        if (const char* p = std::getenv("DIFFAZY_TRACE")) f = std::fopen(p, "w");
    }
    return f;
}

void traceDraw(const char* who, int dmg) {
    if (FILE* f = traceFile()) {
        std::fprintf(f, "%s damage=%d\n", who, dmg);
        std::fflush(f);
    }
}

char styleOfValue(diff::Kind k) {
    switch (k) {
        case diff::Kind::Added: return 'C';
        case diff::Kind::Removed: return 'E';
        case diff::Kind::Changed: return 'G';
        case diff::Kind::Blank: return 'I';
        default: return 'A';
    }
}
char styleOfKey(diff::Kind k) {
    switch (k) {
        case diff::Kind::Added: return 'D';
        case diff::Kind::Removed: return 'F';
        case diff::Kind::Changed: return 'H';
        case diff::Kind::Blank: return 'I';
        default: return 'B';
    }
}

std::string padRight(const std::string& s, size_t w) {
    if (s.size() >= w) return s;
    return s + std::string(w - s.size(), ' ');
}
}  // namespace

// ----------------------------------------------------------------- CodeView
CodeView::CodeView(int x, int y, int w, int h) : Fl_Text_Display(x, y, w, h) {
    box(FL_FLAT_BOX);
    color(th::blankBg);
    textcolor(th::sameFg);
    textfont(FL_COURIER);
    textsize(MONO_SIZE);
    selection_color(th::accentDim);
    cursor_color(th::text);
    wrap_mode(Fl_Text_Display::WRAP_NONE, 0);
    linenumber_width(0);
    scrollbar_size(11);
    th::styleScrollbar(mHScrollBar);
    th::styleScrollbar(mVScrollBar);
}

void CodeView::hideScrollbars() {
    mHScrollBar->hide();
    mVScrollBar->hide();
}

void CodeView::draw() { Fl_Text_Display::draw(); }

EditorView::EditorView(int x, int y, int w, int h) : Fl_Text_Editor(x, y, w, h) {
    scrollbar_size(11);
    th::styleScrollbar(mHScrollBar);
    th::styleScrollbar(mVScrollBar);
}

void EditorView::draw() {
    traceDraw("ED", damage());
    Fl_Text_Editor::draw();
}

// ---------------------------------------------------------------- InputPane
InputPane::InputPane(int x, int y, int w, int h, const char* title)
    : Fl_Group(x, y, w, h), title_(title ? title : "") {
    box(FL_NO_BOX);
    ed_ = new EditorView(x + 18, y + 42, w - 36, h - 60);
    ed_->box(FL_FLAT_BOX);
    ed_->color(th::panelAlt);
    ed_->textcolor(th::text);
    ed_->textfont(FL_COURIER);
    ed_->textsize(13);
    ed_->selection_color(th::accentDim);
    ed_->cursor_color(th::text);
    ed_->buffer(new Fl_Text_Buffer());
    ed_->buffer()->canUndo(true);
    end();
}

void InputPane::setBadge(const std::string& s, bool warn) {
    badge_ = s;
    badgeWarn_ = warn;
    redraw();
}

void InputPane::setTitle(const std::string& t) {
    title_ = t;
    redraw();
}

void InputPane::resize(int x, int y, int w, int h) {
    Fl_Group::resize(x, y, w, h);
    if (ed_) ed_->resize(x + 18, y + 42, w - 36, h - 60);
}

void InputPane::draw() {
    traceDraw("IN", damage());

    // FLTK marks every ancestor of a damaged child with FL_DAMAGE_CHILD only,
    // and Fl_Group::draw_children() then redraws nothing but the damaged child
    // itself. Painting the card on such a repaint would wipe the editor's
    // pixels while Fl_Text_Display::draw() (seeing FL_DAMAGE_CHILD) repaints
    // neither its background nor its text - the text would vanish for good.
    // So the chrome is only painted on a genuine full redraw.
    const bool full = (damage() & ~FL_DAMAGE_CHILD) != 0;
    int cx = x() + 8, cy = y() + 6, cw = w() - 16, ch = h() - 12;

    if (full) {
        fl_rectf(x(), y(), w(), h(), th::bg);
        th::fillRound(cx, cy, cw, ch, 10, th::panel);
        th::strokeRound(cx, cy, cw, ch, 10, th::border);

        th::label(title_.c_str(), cx + 12, cy + 5, cw - 24, 24, FL_ALIGN_LEFT | FL_ALIGN_INSIDE,
                  th::text, FL_HELVETICA, 12);

        if (!badge_.empty()) {
            fl_font(FL_HELVETICA, 11);
            int tw = int(fl_width(badge_.c_str())) + 18;
            int bx = cx + cw - tw - 12;
            int by = cy + 7;
            Fl_Color bgc = badgeWarn_ ? th::rgb(0x3A2410) : th::rgb(0x1B2C3E);
            Fl_Color fgc = badgeWarn_ ? th::rgb(0xFFB86B) : th::rgb(0x8FBCF0);
            th::fillRound(bx, by, tw, 19, 9, bgc);
            th::label(badge_.c_str(), bx, by, tw, 19, FL_ALIGN_CENTER | FL_ALIGN_INSIDE, fgc,
                      FL_HELVETICA, 11);
        }
    }

    Fl_Group::draw();

    if (full && ed_ && ed_->buffer()->length() == 0) {
        th::label("Dán hoặc mở file JSON / XML / văn bản ở đây…", cx + 24, cy + 44, cw - 40, 24,
                  FL_ALIGN_LEFT | FL_ALIGN_INSIDE, th::textFaint, FL_COURIER, 13);
    }
}

// ----------------------------------------------------------------- DiffPane
DiffPane::DiffPane(int x, int y, int w, int h) : Fl_Group(x, y, w, h) {
    box(FL_NO_BOX);
    styleTable();

    ga_ = new CodeView(x, y, gutterW_, h);
    pa_ = new CodeView(x + gutterW_ + 1, y, w - gutterW_ - 1, h);
    gb_ = new CodeView(x, y, gutterW_, h);
    pb_ = new CodeView(x + gutterW_ + 1, y, w - gutterW_ - 1, h);

    ba_ = new Fl_Text_Buffer();
    bb_ = new Fl_Text_Buffer();
    sa_ = new Fl_Text_Buffer();
    sb_ = new Fl_Text_Buffer();
    gaBuf_ = new Fl_Text_Buffer();
    gbBuf_ = new Fl_Text_Buffer();
    gaSty_ = new Fl_Text_Buffer();
    gbSty_ = new Fl_Text_Buffer();

    ba_->canUndo(false);
    bb_->canUndo(false);
    sa_->canUndo(false);
    sb_->canUndo(false);
    gaBuf_->canUndo(false);
    gbBuf_->canUndo(false);
    gaSty_->canUndo(false);
    gbSty_->canUndo(false);

    pa_->buffer(ba_);
    pb_->buffer(bb_);
    ga_->buffer(gaBuf_);
    gb_->buffer(gbBuf_);

    pa_->highlight_data(sa_, style_, 9, 'A', nullptr, nullptr);
    pb_->highlight_data(sb_, style_, 9, 'A', nullptr, nullptr);
    ga_->highlight_data(gaSty_, style_, 9, 'A', nullptr, nullptr);
    gb_->highlight_data(gbSty_, style_, 9, 'A', nullptr, nullptr);

    ga_->hideScrollbars();
    gb_->hideScrollbars();

    end();
    layoutChildren();
    Fl::add_timeout(0.06, syncCb, this);
}

void DiffPane::styleTable() {
    auto entry = [](Fl_Color fg, Fl_Color bgc) {
        Fl_Text_Display::Style_Table_Entry e;
        e.color = fg;
        e.font = FL_COURIER;
        e.size = MONO_SIZE;
        e.attr = Fl_Text_Display::ATTR_BGCOLOR_EXT;
        e.bgcolor = bgc;
        return e;
    };
    style_[0] = entry(th::sameFg, th::sameBg);  // 'A' value, unchanged
    style_[1] = entry(th::sameKey, th::sameBg);  // 'B' key, unchanged
    style_[2] = entry(th::addFg, th::addBg);     // 'C'
    style_[3] = entry(th::addKey, th::addBg);    // 'D'
    style_[4] = entry(th::delFg, th::delBg);     // 'E'
    style_[5] = entry(th::delKey, th::delBg);    // 'F'
    style_[6] = entry(th::chgFg, th::chgBg);     // 'G'
    style_[7] = entry(th::chgKey, th::chgBg);    // 'H'
    style_[8] = entry(th::blankBg, th::blankBg);  // 'I' absent side
}

void DiffPane::resize(int x, int y, int w, int h) {
    Fl_Group::resize(x, y, w, h);
    layoutChildren();
}

void DiffPane::layoutChildren() {
    int cx = x() + 8, cy = y() + 6, cw = w() - 16, ch = h() - 12;
    const int headerH = 34;
    int bodyY = cy + headerH;
    int bodyH = ch - headerH;
    if (bodyH < 10) bodyH = 10;

    int half = cw / 2;
    int leftX = cx;
    int leftW = half - 1;
    int rightX = cx + half + 1;
    int rightW = cw - half - 1;

    ga_->resize(leftX, bodyY, gutterW_, bodyH);
    pa_->resize(leftX + gutterW_ + 1, bodyY, leftW - gutterW_ - 1, bodyH);
    gb_->resize(rightX, bodyY, gutterW_, bodyH);
    pb_->resize(rightX + gutterW_ + 1, bodyY, rightW - gutterW_ - 1, bodyH);
}

void DiffPane::setStats(int same, int added, int removed, int changed) {
    same_ = same;
    added_ = added;
    removed_ = removed;
    changed_ = changed;
    redraw();
}

void DiffPane::setNote(const std::string& note) {
    note_ = note;
    redraw();
}

void DiffPane::setRows(const std::vector<ViewRow>& rows, bool structured) {
    size_t maxKey = 0;
    if (structured) {
        for (size_t i = 0; i < rows.size(); ++i) maxKey = std::max(maxKey, rows[i].key.size());
    }

    int digits = 1;
    for (int n = int(rows.size()); n >= 10; n /= 10) ++digits;
    gutterW_ = 16 + digits * 8;
    if (gutterW_ < 34) gutterW_ = 34;

    std::string ta, tb, stA, stB, tgA, tgB, gsA, gsB, pl;
    pl.reserve(rows.size() * 32);

    auto appendStyled = [](std::string& txt, std::string& sty, const std::string& line, char st) {
        txt += line;
        sty.append(line.size(), st);
        txt += '\n';
        sty += st;
    };

    const size_t keyLen = maxKey + 3;  // "key" + " = "
    int rowNo = 0;
    rowCount_ = int(rows.size());

    for (size_t i = 0; i < rows.size(); ++i) {
        const ViewRow& r = rows[i];
        ++rowNo;

        std::string la, lb;
        if (r.hasA) la = structured ? padRight(r.key, maxKey) + " = " + r.aVal : r.aVal;
        if (r.hasB) lb = structured ? padRight(r.key, maxKey) + " = " + r.bVal : r.bVal;

        char vst = styleOfValue(r.kind);
        char kst = styleOfKey(r.kind);

        auto buildStyle = [&](const std::string& line) {
            std::string out;
            for (size_t c = 0; c < line.size(); ++c) out += (structured && c < keyLen) ? kst : vst;
            return out;
        };

        std::string saLine = r.hasA ? buildStyle(la) : std::string("I");
        std::string sbLine = r.hasB ? buildStyle(lb) : std::string("I");
        if (!r.hasA) la = " ";
        if (!r.hasB) lb = " ";

        appendStyled(ta, stA, la, r.hasA ? vst : 'I');
        appendStyled(tb, stB, lb, r.hasB ? vst : 'I');

        // gutter cell: right aligned number
        int cellChars = gutterW_ / 8 - 1;
        if (cellChars < 1) cellChars = 1;
        auto gutterCell = [&](bool present, int lineNo) {
            std::string num;
            if (present) {
                if (structured) num = std::to_string(rowNo);
                else if (lineNo >= 0) num = std::to_string(lineNo);
            }
            std::string pad(cellChars > int(num.size()) ? size_t(cellChars - int(num.size())) : 0, ' ');
            return pad + num + " ";
        };
        std::string gA = gutterCell(r.hasA, r.aLine);
        std::string gB = gutterCell(r.hasB, r.bLine);
        appendStyled(tgA, gsA, gA, r.hasA ? kst : 'I');
        appendStyled(tgB, gsB, gB, r.hasB ? kst : 'I');

        // clipboard version
        auto lineOf = [&](bool isA) {
            const std::string& v = isA ? r.aVal : r.bVal;
            return structured ? padRight(r.key, maxKey) + " = " + v : v;
        };
        switch (r.kind) {
            case diff::Kind::Same: pl += "  " + lineOf(true) + "\n"; break;
            case diff::Kind::Removed: pl += "- " + lineOf(true) + "\n"; break;
            case diff::Kind::Added: pl += "+ " + lineOf(false) + "\n"; break;
            case diff::Kind::Changed:
                pl += "- " + lineOf(true) + "\n+ " + lineOf(false) + "\n";
                break;
            default: break;
        }
    }
    plain_ = pl;

    ba_->text(ta.c_str());
    sa_->text(stA.c_str());
    gaBuf_->text(tgA.c_str());
    gaSty_->text(gsA.c_str());
    bb_->text(tb.c_str());
    sb_->text(stB.c_str());
    gbBuf_->text(tgB.c_str());
    gbSty_->text(gsB.c_str());

    for (int k = 0; k < 4; ++k) {
        lastTop_[k] = 0;
        lastCol_[k] = 0;
    }
    layoutChildren();
    pa_->scroll(0, 0);
    pb_->scroll(0, 0);
    ga_->scroll(0, 0);
    gb_->scroll(0, 0);
    pa_->redraw();
    pb_->redraw();
    ga_->redraw();
    gb_->redraw();
    redraw();
}

void DiffPane::syncCb(void* v) { static_cast<DiffPane*>(v)->syncTick(); }

void DiffPane::syncTick() {
    CodeView* w[4] = {ga_, pa_, gb_, pb_};
    int curTop[4], curCol[4];
    for (int i = 0; i < 4; ++i) {
        curTop[i] = w[i]->topRow();
        curCol[i] = w[i]->leftCol();
    }
    int src = -1;
    for (int i = 0; i < 4; ++i) {
        if (curTop[i] != lastTop_[i] || curCol[i] != lastCol_[i]) {
            src = i;
            break;
        }
    }
    if (src >= 0) {
        for (int i = 0; i < 4; ++i) {
            if (i == src) continue;
            if (w[i]->topRow() != curTop[src] || w[i]->leftCol() != curCol[src]) {
                w[i]->moveScroll(curTop[src], curCol[src]);
            }
        }
    }
    for (int i = 0; i < 4; ++i) {
        lastTop_[i] = w[i]->topRow();
        lastCol_[i] = w[i]->leftCol();
    }
    Fl::repeat_timeout(0.06, syncCb, this);
}

void DiffPane::draw() {
    traceDraw("DP", damage());

    // Same rule as InputPane: never paint over the code views on a
    // child-only repaint, or their content is lost.
    const bool full = (damage() & ~FL_DAMAGE_CHILD) != 0;
    int cx = x() + 8, cy = y() + 6, cw = w() - 16, ch = h() - 12;
    const int headerH = 34;

    if (full) {
        fl_rectf(x(), y(), w(), h(), th::bg);
        th::fillRound(cx, cy, cw, ch, 10, th::panel);
        th::strokeRound(cx, cy, cw, ch, 10, th::border);

        fl_color(th::border);
        fl_rectf(cx + 1, cy + headerH, cw - 2, 1);

        struct Item {
            const char* text;
            Fl_Color c;
        };
        Item items[4] = {{"Chỉ có ở A", th::delFg},
                         {"Chỉ có ở B", th::addFg},
                         {"Khác giá trị", th::chgFg},
                         {"Giống nhau", th::sameKey}};
        int lx = cx + 14;
        int ly = cy + headerH / 2;
        for (int i = 0; i < 4; ++i) {
            fl_color(items[i].c);
            fl_pie(lx, ly - 4, 8, 8, 0, 360);
            fl_font(FL_HELVETICA, 11);
            fl_color(th::textDim);
            fl_draw(items[i].text, lx + 13, ly + 4);
            lx += 13 + int(fl_width(items[i].text)) + 18;
        }

        if (!note_.empty()) {
            fl_font(FL_HELVETICA, 11);
            fl_color(th::rgb(0xFFB86B));
            int tw = int(fl_width(note_.c_str()));
            fl_draw(note_.c_str(), cx + cw - tw - 14, ly + 4);
        } else {
            char buf[160];
            std::snprintf(buf, sizeof(buf), "%d giống    %d thêm    %d xoá    %d khác", same_,
                          added_, removed_, changed_);
            fl_font(FL_HELVETICA, 11);
            fl_color(th::textDim);
            int tw = int(fl_width(buf));
            fl_draw(buf, cx + cw - tw - 14, ly + 4);
        }
    }

    Fl_Group::draw();

    if (full && rowCount_ == 0) {
        int bodyY = cy + headerH;
        int bodyH = ch - headerH;
        th::label("Chưa có nội dung để so sánh", cx, bodyY + bodyH / 2 - 12, cw, 24,
                  FL_ALIGN_CENTER | FL_ALIGN_INSIDE, th::textFaint, FL_HELVETICA, 13);
    }
}
