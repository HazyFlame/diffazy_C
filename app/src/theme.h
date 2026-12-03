// theme.h - dark palette and small drawing helpers.
#pragma once

#include <FL/Enumerations.H>
#include <FL/Fl_Scrollbar.H>
#include <FL/fl_draw.H>

namespace th {

inline Fl_Color rgb(unsigned hex) {
    return fl_rgb_color(uchar((hex >> 16) & 0xFF), uchar((hex >> 8) & 0xFF), uchar(hex & 0xFF));
}

Fl_Color mix(Fl_Color a, Fl_Color b, float t);

// window / chrome
extern Fl_Color bg;
extern Fl_Color panel;
extern Fl_Color panelAlt;
extern Fl_Color panelHi;
extern Fl_Color border;
extern Fl_Color borderHi;
extern Fl_Color text;
extern Fl_Color textDim;
extern Fl_Color textFaint;
extern Fl_Color accent;
extern Fl_Color accentDim;
extern Fl_Color onAccent;

// diff rows
extern Fl_Color sameBg;
extern Fl_Color sameFg;
extern Fl_Color sameKey;
extern Fl_Color addBg;
extern Fl_Color addFg;
extern Fl_Color addKey;
extern Fl_Color delBg;
extern Fl_Color delFg;
extern Fl_Color delKey;
extern Fl_Color chgBg;
extern Fl_Color chgFg;
extern Fl_Color chgKey;
extern Fl_Color blankBg;

void init();

// Flat, dark scrollbar that matches the palette.
void styleScrollbar(Fl_Scrollbar* sb);

void fillRound(int x, int y, int w, int h, int r, Fl_Color c);
void strokeRound(int x, int y, int w, int h, int r, Fl_Color c);
void label(const char* s, int x, int y, int w, int h, Fl_Align a, Fl_Color c, Fl_Font f = FL_HELVETICA,
           int size = 12);

}  // namespace th
