// widgets.h - flat, dark themed buttons / toggle chips / cycle buttons.
#pragma once

#include <FL/Fl_Button.H>

#include <functional>
#include <string>
#include <vector>

class Btn : public Fl_Button {
public:
    Btn(int x, int y, int w, int h, const char* label = nullptr);
    void primary(bool p) { primary_ = p; }
    void draw() override;
    int handle(int e) override;

private:
    bool primary_ = false;
    bool hover_ = false;
};

class Chip : public Fl_Button {
public:
    Chip(int x, int y, int w, int h, const char* label = nullptr);
    void draw() override;
    int handle(int e) override;

private:
    bool hover_ = false;
};

class CycleBtn : public Fl_Button {
public:
    CycleBtn(int x, int y, int w, int h, const char* label = nullptr);
    void addOption(const std::string& o) { options_.push_back(o); }
    void setIndex(int i);
    int index() const { return index_; }
    void draw() override;
    int handle(int e) override;

    std::function<void(int)> onChange;

private:
    std::vector<std::string> options_;
    int index_ = 0;
    bool hover_ = false;
};
