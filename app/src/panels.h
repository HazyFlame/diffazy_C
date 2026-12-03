// panels.h - input pane (labelled editor) and the aligned side-by-side diff view.
#pragma once

#include <FL/Fl_Group.H>
#include <FL/Fl_Text_Buffer.H>
#include <FL/Fl_Text_Display.H>
#include <FL/Fl_Text_Editor.H>

#include <string>
#include <vector>

#include "diff.h"

// Fl_Text_Display with the bits we need for scroll synchronisation.
class CodeView : public Fl_Text_Display {
public:
    CodeView(int x, int y, int w, int h);
    int topRow() { return scroll_row(); }
    int leftCol() { return scroll_col(); }
    void moveScroll(int top, int col) { scroll(top, col); }
    void hideScrollbars();
    void draw() override;
};

// Fl_Text_Editor with flat, dark scrollbars.
class EditorView : public Fl_Text_Editor {
public:
    EditorView(int x, int y, int w, int h);
    void draw() override;
};

class InputPane : public Fl_Group {
public:
    InputPane(int x, int y, int w, int h, const char* title);
    Fl_Text_Editor* editor() const { return ed_; }
    void setBadge(const std::string& s, bool warn);
    void setTitle(const std::string& t);
    void draw() override;
    void resize(int x, int y, int w, int h) override;

private:
    EditorView* ed_ = nullptr;
    std::string title_;
    std::string badge_;
    bool badgeWarn_ = false;
};

struct ViewRow {
    diff::Kind kind = diff::Kind::Same;
    bool hasA = false, hasB = false;
    std::string key, aVal, bVal;  // key is the same on both sides
    int aLine = -1, bLine = -1;
};

class DiffPane : public Fl_Group {
public:
    DiffPane(int x, int y, int w, int h);

    void setRows(const std::vector<ViewRow>& rows, bool structured);
    void setStats(int same, int added, int removed, int changed);
    void setNote(const std::string& note);
    const std::string& plain() const { return plain_; }
    void draw() override;
    void resize(int x, int y, int w, int h) override;

private:
    void layoutChildren();
    void syncTick();
    static void syncCb(void* v);
    void styleTable();

    CodeView* ga_ = nullptr;
    CodeView* pa_ = nullptr;
    CodeView* gb_ = nullptr;
    CodeView* pb_ = nullptr;
    Fl_Text_Buffer* ba_ = nullptr;
    Fl_Text_Buffer* bb_ = nullptr;
    Fl_Text_Buffer* sa_ = nullptr;
    Fl_Text_Buffer* sb_ = nullptr;
    Fl_Text_Buffer* gaBuf_ = nullptr;
    Fl_Text_Buffer* gbBuf_ = nullptr;
    Fl_Text_Buffer* gaSty_ = nullptr;
    Fl_Text_Buffer* gbSty_ = nullptr;
    Fl_Text_Display::Style_Table_Entry style_[9];
    int lastTop_[4] = {0, 0, 0, 0};
    int lastCol_[4] = {0, 0, 0, 0};
    int same_ = 0, added_ = 0, removed_ = 0, changed_ = 0;
    int gutterW_ = 44;
    int rowCount_ = 0;
    std::string note_;
    std::string plain_;
};
