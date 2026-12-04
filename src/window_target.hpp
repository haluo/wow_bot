#pragma once

#include "capture.hpp"
#include <windows.h>

namespace wow {

HWND find_capture_window(const std::wstring& title);
Frame capture_window(HWND window, std::optional<Region> region = {});

} // wow 命名空间
