#pragma once

#include "calibrate/calibration.hpp"
#include <windows.h>

namespace wow::calibrate {

class Canvas {
public:
    static bool register_class(HINSTANCE instance);
    void attach(HWND window);
    void display(Calibration* data, bool fit);
    void repaint() const { InvalidateRect(window_, nullptr, FALSE); }
private:
    static LRESULT CALLBACK procedure(HWND window, UINT msg, WPARAM w, LPARAM l);
    LRESULT handle(UINT msg, WPARAM w, LPARAM l);
    RECT image_rect() const;
    void update_thumbnail();
    std::optional<Point> pixel_at(int x, int y, bool clamp) const;
    void paint(HDC dc) const;
    void scroll(int bar, int distance);

    HWND window_ = nullptr;
    Calibration* data_ = nullptr;
    bool fit_ = true;
    std::optional<Frame> thumbnail_;
    std::optional<Point> first_, last_;
};

} // wow::calibrate 命名空间
