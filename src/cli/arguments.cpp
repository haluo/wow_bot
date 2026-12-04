#include "cli/scene_commands.hpp"

#include <cerrno>
#include <cwchar>
#include <stdexcept>

namespace wow::cli {

bool Arguments::consume(std::wstring_view value) {
    if (!count_ || peek() != value) return false;
    take();
    return true;
}

const wchar_t* Arguments::take() {
    if (!count_) throw std::invalid_argument("参数不完整，请使用 --help 查看用法");
    --count_;
    return *values_++;
}

int Arguments::number() {
    const auto* s = take();
    wchar_t* end{};
    errno = 0;
    const long n = std::wcstol(s, &end, 10);
    if (s == end || *end || errno == ERANGE || n < 0)
        throw std::invalid_argument("参数应为非负整数");
    return static_cast<int>(n);
}

namespace {

std::uint8_t byte(Arguments& args) {
    const int value = args.number();
    if (value > 255) throw std::invalid_argument("颜色通道和容差须在 0 到 255 之间");
    return static_cast<std::uint8_t>(value);
}

} // 匿名命名空间

Rgb rgb(Arguments& args) { return {byte(args), byte(args), byte(args)}; }

PointRule point_rule(Arguments& args) {
    return {args.number(), args.number(), rgb(args), byte(args)};
}

} // wow::cli 命名空间
