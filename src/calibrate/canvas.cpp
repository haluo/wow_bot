#include "calibrate/canvas.hpp"
#include "calibrate/controls.h"
#include <windowsx.h>
#include <algorithm>
#include <cwchar>

namespace wow::calibrate {
namespace {
int scale(int value, int dest, int source) {
    return static_cast<int>(static_cast<long long>(value) * dest / source);
}

int project(int pixel, int dest, int source) {
    return static_cast<int>((static_cast<long long>(pixel) * dest + source - 1) / source);
}

void outline(HDC dc, RECT rect, COLORREF color) {
    const auto brush = CreateSolidBrush(color);
    FrameRect(dc, &rect, brush);
    DeleteObject(brush);
}
} // 匿名命名空间

bool Canvas::register_class(HINSTANCE instance) {
    WNDCLASSW type{};
    type.lpfnWndProc = procedure;
    type.hInstance = instance;
    type.hCursor = LoadCursorW(nullptr, IDC_CROSS);
    type.lpszClassName = L"WowCalibrationCanvas";
    return RegisterClassW(&type) != 0;
}

void Canvas::attach(HWND window) {
    window_ = window;
    SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
}

void Canvas::display(Calibration* data, bool fit) {
    if (GetCapture() == window_) ReleaseCapture();
    data_ = data;
    fit_ = fit;
    thumbnail_.reset();
    const bool bars = data && !fit;
    ShowScrollBar(window_, SB_BOTH, bars);
    if (bars) {
        RECT r{};
        GetClientRect(window_, &r);
        const auto& frame = data_->preview().frame;
        SCROLLINFO info{sizeof(info), SIF_RANGE | SIF_PAGE | SIF_POS | SIF_DISABLENOSCROLL};
        info.nMax = frame.width() - 1;
        info.nPage = r.right;
        SetScrollInfo(window_, SB_HORZ, &info, TRUE);
        info.nMax = frame.height() - 1;
        info.nPage = r.bottom;
        SetScrollInfo(window_, SB_VERT, &info, TRUE);
    }
    update_thumbnail();
    repaint();
}

RECT Canvas::image_rect() const {
    RECT area{};
    GetClientRect(window_, &area);
    const Frame& f = data_->preview().frame;
    int width = f.width(), height = f.height();
    if (fit_ && (width > area.right || height > area.bottom)) {
        const double factor = std::min(double(area.right) / width, double(area.bottom) / height);
        width = std::max(1, static_cast<int>(width * factor));
        height = std::max(1, static_cast<int>(height * factor));
    }
    int x = std::max(0L, (area.right - width) / 2);
    int y = std::max(0L, (area.bottom - height) / 2);
    if (!fit_) {
        x -= GetScrollPos(window_, SB_HORZ);
        y -= GetScrollPos(window_, SB_VERT);
    }
    return {x, y, x + width, y + height};
}

void Canvas::update_thumbnail() {
    if (!data_ || !fit_) return;
    const auto& f = data_->preview().frame;
    const RECT r = image_rect();
    const int width = r.right - r.left, height = r.bottom - r.top;
    if (width == f.width() && height == f.height()) {
        thumbnail_.reset();
        return;
    }
    if (thumbnail_ && thumbnail_->width() == width && thumbnail_->height() == height) return;
    thumbnail_.emplace(width, height);
    // 使用与取色相同的坐标换算生成缩略图，避免显示驱动选择相邻像素。
    for (int y = 0; y < height; ++y) {
        const auto* row = f.data() + static_cast<std::size_t>(scale(y, f.height(), height)) * f.width();
        auto* out = thumbnail_->data() + static_cast<std::size_t>(y) * width;
        for (int x = 0; x < width; ++x) out[x] = row[scale(x, f.width(), width)];
    }
}

std::optional<Point> Canvas::pixel_at(int x, int y, bool clamp) const {
    if (!data_) return {};
    const RECT r = image_rect();
    if (!clamp && !PtInRect(&r, POINT{x, y})) return {};
    x = std::clamp<LONG>(x, r.left, r.right - 1);
    y = std::clamp<LONG>(y, r.top, r.bottom - 1);
    const auto& f = data_->preview().frame;
    return Point{scale(x - r.left, f.width(), r.right - r.left),
                 scale(y - r.top, f.height(), r.bottom - r.top)};
}

void Canvas::paint(HDC dc) const {
    RECT area{};
    GetClientRect(window_, &area);
    FillRect(dc, &area, GetSysColorBrush(COLOR_APPWORKSPACE));
    if (!data_) return;
    const auto& f = data_->preview().frame;
    const auto& shown = thumbnail_ ? *thumbnail_ : f;
    const RECT r = image_rect();
    const int width = r.right - r.left, height = r.bottom - r.top;
    BITMAPINFO info{};
    auto& h = info.bmiHeader;
    h.biSize = sizeof(h);
    h.biWidth = shown.width();
    h.biHeight = -shown.height();
    h.biPlanes = 1;
    h.biBitCount = 32;
    h.biCompression = BI_RGB;
    SetStretchBltMode(dc, COLORONCOLOR);
    StretchDIBits(dc, r.left, r.top, width, height, 0, 0, shown.width(), shown.height(), shown.data(),
                  &info, DIB_RGB_COLORS, SRCCOPY);
    for (const auto& p : data_->points) {
        if (!f.contains(p.x, p.y)) continue;
        const int x = r.left + std::min(width - 1, project(p.x, width, f.width()));
        const int y = r.top + std::min(height - 1, project(p.y, height, f.height()));
        outline(dc, {x - 3, y - 3, x + 4, y + 4}, RGB(255, 255, 255));
        outline(dc, {x - 4, y - 4, x + 5, y + 5}, RGB(24, 57, 69));
    }
    auto box = data_->box;
    if (first_ && last_) box = selection(*first_, *last_);
    if (box && !data_->comparison) {
        const RECT b{r.left + project(box->x, width, f.width()), r.top + project(box->y, height, f.height()),
                     r.left + project(box->x + box->width, width, f.width()),
                     r.top + project(box->y + box->height, height, f.height())};
        outline(dc, b, RGB(248, 186, 49));
    }
}

void Canvas::scroll(int bar, int distance) {
    SetScrollPos(window_, bar, GetScrollPos(window_, bar) + distance, TRUE);
    repaint();
}

LRESULT Canvas::handle(UINT msg, WPARAM w, LPARAM l) {
    switch (msg) {
    case WM_SIZE:
        update_thumbnail();
        repaint();
        return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps{};
        const auto dc = BeginPaint(window_, &ps);
        paint(dc);
        EndPaint(window_, &ps);
        return 0;
    }
    case WM_LBUTTONDOWN:
        if (data_ && !data_->comparison) {
            first_ = pixel_at(GET_X_LPARAM(l), GET_Y_LPARAM(l), false);
            last_ = first_;
            if (first_) SetCapture(window_);
        }
        return 0;
    case WM_MOUSEMOVE: {
        const auto p = pixel_at(GET_X_LPARAM(l), GET_Y_LPARAM(l), first_.has_value());
        if (p) {
            wchar_t text[100]{};
            const auto& c = data_->preview().frame.at(p->x, p->y);
            std::swprintf(text, 100, L"(%d, %d)    RGB  %d, %d, %d", p->x, p->y, c.red, c.green, c.blue);
            SetDlgItemTextW(GetParent(window_), ID_PIXEL, text);
        }
        if (first_) { last_ = p; repaint(); }
        return 0;
    }
    case WM_LBUTTONUP:
        if (first_) {
            const Point a = *first_;
            const auto b = pixel_at(GET_X_LPARAM(l), GET_Y_LPARAM(l), true);
            ReleaseCapture();
            if (a.x == b->x && a.y == b->y) data_->add_point(a);
            else data_->box = selection(a, *b);
            SendMessageW(GetParent(window_), WM_COMMAND, ID_CANVAS, 0);
        }
        return 0;
    case WM_CAPTURECHANGED:
        first_.reset();
        last_.reset();
        repaint();
        return 0;
    case WM_MOUSEWHEEL:
        if (!fit_) scroll((GET_KEYSTATE_WPARAM(w) & MK_SHIFT) ? SB_HORZ : SB_VERT,
                          -GET_WHEEL_DELTA_WPARAM(w) * 48 / WHEEL_DELTA);
        return 0;
    case WM_HSCROLL:
    case WM_VSCROLL: {
        const int bar = msg == WM_HSCROLL ? SB_HORZ : SB_VERT;
        SCROLLINFO info{sizeof(info), SIF_ALL};
        GetScrollInfo(window_, bar, &info);
        switch (LOWORD(w)) {
        case SB_LINEUP: scroll(bar, -16); break;
        case SB_LINEDOWN: scroll(bar, 16); break;
        case SB_PAGEUP: scroll(bar, -static_cast<int>(info.nPage)); break;
        case SB_PAGEDOWN: scroll(bar, static_cast<int>(info.nPage)); break;
        case SB_THUMBTRACK:
        case SB_THUMBPOSITION: scroll(bar, info.nTrackPos - info.nPos); break;
        }
        return 0;
    }
    }
    return DefWindowProcW(window_, msg, w, l);
}

LRESULT CALLBACK Canvas::procedure(HWND window, UINT msg, WPARAM w, LPARAM l) {
    auto* self = reinterpret_cast<Canvas*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    if (self) {
        try { return self->handle(msg, w, l); }
        catch (const std::exception&) { MessageBoxW(window, L"处理图像选择失败", L"图色标定", MB_ICONERROR); }
    }
    return DefWindowProcW(window, msg, w, l);
}

} // wow::calibrate 命名空间
