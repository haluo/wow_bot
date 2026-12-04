#include "window_target.hpp"

#include <windows.h>
#include <stdexcept>

namespace wow {
namespace {

struct DesktopDC {
    HDC handle = GetDC(nullptr);
    ~DesktopDC() { if (handle) ReleaseDC(nullptr, handle); }
};

struct MemoryDC {
    HDC handle;
    ~MemoryDC() { if (handle) DeleteDC(handle); }
};

struct Bitmap {
    HBITMAP handle;
    ~Bitmap() { if (handle) DeleteObject(handle); }
};

} // 匿名命名空间

HWND find_capture_window(const std::wstring& title) {
    if (title.empty())
        throw std::invalid_argument("窗口标题不能为空");
    HWND found = nullptr;
    HWND current = nullptr;
    while ((current = FindWindowExW(nullptr, current, nullptr, title.c_str())) != nullptr) {
        if (!IsWindowVisible(current)) continue;
        if (found)
            throw std::runtime_error("存在多个同名可见窗口，无法确定截图目标");
        found = current;
    }
    if (!found)
        throw std::runtime_error("找不到该标题的可见窗口");
    if (IsIconic(found))
        throw std::runtime_error("请先还原已最小化的窗口");
    return found;
}

Frame capture_client(const std::wstring& title, std::optional<Region> region) {
    return capture_window(find_capture_window(title), region);
}

Frame capture_window(HWND window, std::optional<Region> region) {
    RECT client{};
    if (!GetClientRect(window, &client))
        throw std::runtime_error("无法读取窗口客户区");
    const Region area = region.value_or(Region{0, 0, client.right, client.bottom});
    if (area.width <= 0 || area.height <= 0 || area.x < 0 || area.y < 0 ||
        area.x > client.right - area.width || area.y > client.bottom - area.height)
        throw std::out_of_range("截图区域超出窗口客户区或宽高无效");

    POINT origin{area.x, area.y};
    if (!ClientToScreen(window, &origin))
        throw std::runtime_error("无法将客户区坐标转换为屏幕坐标");
    const auto left = GetSystemMetrics(SM_XVIRTUALSCREEN);
    const auto top = GetSystemMetrics(SM_YVIRTUALSCREEN);
    if (origin.x < left || origin.y < top ||
        static_cast<long long>(origin.x) + area.width > static_cast<long long>(left) + GetSystemMetrics(SM_CXVIRTUALSCREEN) ||
        static_cast<long long>(origin.y) + area.height > static_cast<long long>(top) + GetSystemMetrics(SM_CYVIRTUALSCREEN))
        throw std::out_of_range("截图区域超出桌面边界");

    Frame frame(area.width, area.height);
    DesktopDC desktop;
    if (!desktop.handle)
        throw std::runtime_error("无法访问桌面设备上下文");
    Bitmap bitmap{CreateCompatibleBitmap(desktop.handle, area.width, area.height)};
    MemoryDC memory{CreateCompatibleDC(desktop.handle)};
    if (!bitmap.handle || !memory.handle)
        throw std::runtime_error("无法分配截图资源");
    auto previous = SelectObject(memory.handle, bitmap.handle);
    if (!previous || previous == HGDI_ERROR)
        throw std::runtime_error("无法选择截图位图");
    if (!BitBlt(memory.handle, 0, 0, area.width, area.height, desktop.handle,
                origin.x, origin.y, SRCCOPY | CAPTUREBLT))
        throw std::runtime_error("复制屏幕像素失败");
    // GetDIBits 要求待导出的位图已经从设备上下文中移出。
    if (!SelectObject(memory.handle, previous))
        throw std::runtime_error("无法释放选中的截图位图");

    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = area.width;
    info.bmiHeader.biHeight = -area.height;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    if (GetDIBits(desktop.handle, bitmap.handle, 0, area.height, frame.data(), &info,
                  DIB_RGB_COLORS) != area.height)
        throw std::runtime_error("读取截图像素失败");
    return frame;
}

} // wow 命名空间
