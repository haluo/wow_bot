#pragma once

#include "frame.hpp"
#include <optional>

namespace wow {

// 截图区域相对于客户区左上角，单位为物理像素。
Frame capture_client(const std::wstring& title, std::optional<Region> region = std::nullopt);

} // wow 命名空间
