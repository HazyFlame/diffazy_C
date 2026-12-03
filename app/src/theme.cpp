#include "theme.h"

#include <FL/Fl.H>

namespace th {

Fl_Color bg, panel, panelAlt, panelHi, border, borderHi, text, textDim, textFaint, accent, accentDim,
    onAccent;
Fl_Color sameBg, sameFg, sameKey, addBg, addFg, addKey, delBg, delFg, delKey, chgBg, chgFg, chgKey,
    blankBg;

Fl_Color mix(Fl_Color a, Fl_Color b, float t) {
    if (t < 0) t = 0;
    if (t > 1) t = 1;
    unsigned ar = (a >> 24) & 0xFF, ag = (a >> 16) & 0xFF, ab = (a >> 8) & 0xFF;
    unsigned br = (b >> 24) & 0xFF, bgc = (b >> 16) & 0xFF, bb = (b >> 8) & 0xFF;
    unsigned r = unsigned(ar + (int(br) - int(ar)) * t);
    unsigned g = unsigned(ag + (int(bgc) - int(ag)) * t);
    unsigned bl = unsigned(ab + (int(bb) - int(ab)) * t);
    return fl_rgb_color(uchar(r), uchar(g), uchar(bl));
}

void init() {
    Fl::scheme(nullptr);
    Fl::set_font(FL_HELVETICA, "Segoe UI");
    Fl::set_font(FL_COURIER, "Consolas");

    bg = rgb(0x17191C);
    panel = rgb(0x202329);
    panelAlt = rgb(0x1B1E23);
    panelHi = rgb(0x2A2E35);
    border = rgb(0x31353C);
    borderHi = rgb(0x424852);
    text = rgb(0xDFE3E8);
    textDim = rgb(0x8B939E);
    textFaint = rgb(0x606874);
    accent = rgb(0x4C8DFF);
    accentDim = rgb(0x2B4A78);
    onAccent = rgb(0x0A1018);

    sameBg = rgb(0x1E2126);
    sameFg = rgb(0xC2C8D0);
    sameKey = rgb(0x7A838F);
    addBg = rgb(0x12301F);
    addFg = rgb(0x8BE3A9);
    addKey = rgb(0x50996C);
    delBg = rgb(0x34181D);
    delFg = rgb(0xFFA0A9);
    delKey = rgb(0xA5636D);
    chgBg = rgb(0x2F2711);
    chgFg = rgb(0xFFD27D);
    chgKey = rgb(0xA5843F);
    blankBg = rgb(0x16181B);

    // Default widget colours so stock FLTK sub-widgets (scrollbars, menus,
    // tooltips) blend in with the custom palette.
    Fl::set_color(FL_BACKGROUND_COLOR, uchar((panel >> 24) & 0xFF), uchar((panel >> 16) & 0xFF),
                  uchar((panel >> 8) & 0xFF));
    Fl::set_color(FL_BACKGROUND2_COLOR, uchar((panelAlt >> 24) & 0xFF),
                  uchar((panelAlt >> 16) & 0xFF), uchar((panelAlt >> 8) & 0xFF));
    Fl::set_color(FL_FOREGROUND_COLOR, uchar((text >> 24) & 0xFF), uchar((text >> 16) & 0xFF),
                  uchar((text >> 8) & 0xFF));
    Fl::set_color(FL_INACTIVE_COLOR, uchar((textDim >> 24) & 0xFF), uchar((textDim >> 16) & 0xFF),
                  uchar((textDim >> 8) & 0xFF));
    Fl::set_color(FL_SELECTION_COLOR, uchar((accentDim >> 24) & 0xFF),
                  uchar((accentDim >> 16) & 0xFF), uchar((accentDim >> 8) & 0xFF));
}

void styleScrollbar(Fl_Scrollbar* sb) {
    if (!sb) return;
    sb->box(FL_FLAT_BOX);
    sb->slider(FL_FLAT_BOX);
    sb->color(panelAlt);
    sb->selection_color(rgb(0x3B4048));
    sb->labelcolor(textFaint);
}

void fillRound(int x, int y, int w, int h, int r, Fl_Color c) {
    fl_color(c);
    fl_rounded_rectf(x, y, w, h, r);
}

void strokeRound(int x, int y, int w, int h, int r, Fl_Color c) {
    fl_color(c);
    fl_rounded_rect(x, y, w, h, r);
}

void label(const char* s, int x, int y, int w, int h, Fl_Align a, Fl_Color c, Fl_Font f, int size) {
    fl_font(f, size);
    fl_color(c);
    fl_draw(s, x, y, w, h, a);
}

}  // namespace th
