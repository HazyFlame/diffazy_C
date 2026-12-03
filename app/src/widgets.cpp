#include "widgets.h"

#include <FL/fl_draw.H>

#include "theme.h"

Btn::Btn(int x, int y, int w, int h, const char* label) : Fl_Button(x, y, w, h, label) {
    box(FL_NO_BOX);
    clear_visible_focus();
    labelsize(12);
}

void Btn::draw() {
    Fl_Color base = primary_ ? th::accent : th::panel;
    if (!active_r()) {
        base = th::panel;
    } else if (value()) {
        base = th::mix(base, th::rgb(0x000000), 0.25f);
    } else if (hover_) {
        base = th::mix(base, th::rgb(0xFFFFFF), primary_ ? 0.13f : 0.08f);
    }
    th::fillRound(x(), y(), w(), h(), 7, base);
    if (!primary_) th::strokeRound(x(), y(), w(), h(), 7, hover_ ? th::borderHi : th::border);
    Fl_Color fg = primary_ ? th::onAccent : (active_r() ? th::text : th::textFaint);
    th::label(label(), x(), y(), w(), h(), FL_ALIGN_CENTER | FL_ALIGN_INSIDE, fg, FL_HELVETICA, 12);
}

int Btn::handle(int e) {
    if (e == FL_ENTER) {
        hover_ = true;
        redraw();
    } else if (e == FL_LEAVE) {
        hover_ = false;
        redraw();
    }
    return Fl_Button::handle(e);
}

Chip::Chip(int x, int y, int w, int h, const char* label) : Fl_Button(x, y, w, h, label) {
    box(FL_NO_BOX);
    clear_visible_focus();
    type(FL_TOGGLE_BUTTON);
    labelsize(12);
}

void Chip::draw() {
    bool on = value() != 0;
    Fl_Color base = on ? th::rgb(0x1E3A5F) : th::panel;
    if (hover_) base = th::mix(base, th::rgb(0xFFFFFF), 0.07f);
    th::fillRound(x(), y(), w(), h(), 6, base);
    th::strokeRound(x(), y(), w(), h(), 6, on ? th::accent : (hover_ ? th::borderHi : th::border));

    int cx = x() + 10;
    int cy = y() + h() / 2;
    if (on) {
        fl_color(th::accent);
        fl_pie(cx - 3, cy - 3, 7, 7, 0, 360);
    } else {
        fl_color(th::textFaint);
        fl_arc(cx - 3, cy - 3, 7, 7, 0, 360);
    }
    th::label(label(), x() + 20, y(), w() - 26, h(), FL_ALIGN_LEFT | FL_ALIGN_INSIDE,
              on ? th::rgb(0xBFD4F5) : th::textDim, FL_HELVETICA, 12);
}

int Chip::handle(int e) {
    if (e == FL_ENTER) {
        hover_ = true;
        redraw();
    } else if (e == FL_LEAVE) {
        hover_ = false;
        redraw();
    }
    return Fl_Button::handle(e);
}

CycleBtn::CycleBtn(int x, int y, int w, int h, const char* label) : Fl_Button(x, y, w, h, label) {
    box(FL_NO_BOX);
    clear_visible_focus();
    labelsize(12);
}

void CycleBtn::setIndex(int i) {
    if (options_.empty()) return;
    index_ = ((i % int(options_.size())) + int(options_.size())) % int(options_.size());
    redraw();
}

void CycleBtn::draw() {
    Fl_Color base = hover_ ? th::panelHi : th::panel;
    th::fillRound(x(), y(), w(), h(), 7, base);
    th::strokeRound(x(), y(), w(), h(), 7, hover_ ? th::borderHi : th::border);
    // Show the current option, not the label given at construction time.
    const char* text = (!options_.empty() && index_ >= 0 && index_ < int(options_.size()))
                           ? options_[size_t(index_)].c_str()
                           : label();
    th::label(text, x() + 12, y(), w() - 30, h(), FL_ALIGN_LEFT | FL_ALIGN_INSIDE, th::text,
              FL_HELVETICA, 12);
    // caret
    int cx = x() + w() - 16;
    int cy = y() + h() / 2;
    fl_color(th::textDim);
    fl_polygon(cx - 4, cy - 2, cx + 4, cy - 2, cx, cy + 3);
}

int CycleBtn::handle(int e) {
    if (e == FL_ENTER) {
        hover_ = true;
        redraw();
    } else if (e == FL_LEAVE) {
        hover_ = false;
        redraw();
    } else if (e == FL_PUSH) {
        if (!options_.empty()) {
            setIndex(index_ + 1);
            if (onChange) onChange(index_);
        }
        redraw();
        return 1;
    }
    return Fl_Button::handle(e);
}
