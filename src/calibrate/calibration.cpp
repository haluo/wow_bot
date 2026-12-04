#include "calibrate/calibration.hpp"

#include <algorithm>
#include <stdexcept>

namespace wow::calibrate {
namespace {
// PowerShell 单引号字符串也识别弯引号，路径按字面值传给程序。
std::wstring literal(const std::wstring& value) {
    std::wstring result = L"'";
    for (wchar_t c : value) {
        if (c == L'\'' || c == L'\u2018' || c == L'\u2019' || c == L'\u201a' || c == L'\u201b')
            result += L'\'';
        result += c;
    }
    return result + L"'";
}

std::wstring numbers(std::initializer_list<int> values) {
    std::wstring result;
    for (int value : values) result += L" " + std::to_wstring(value);
    return result;
}
} // 匿名命名空间

Region selection(Point first, Point last) {
    const int x = std::min(first.x, last.x), y = std::min(first.y, last.y);
    return {x, y, std::max(first.x, last.x) - x + 1, std::max(first.y, last.y) - y + 1};
}

void Calibration::add_point(Point p) {
    const auto& pixel = sample.frame.at(p.x, p.y);
    for (const auto& rule : points)
        if (rule.x == p.x && rule.y == p.y) return;
    points.push_back({p.x, p.y, {pixel.red, pixel.green, pixel.blue}, tolerance});
}

void Calibration::set_tolerance(int value) {
    if (value < 0 || value > 255) throw std::invalid_argument("容差须在 0 到 255 之间");
    tolerance = value;
    for (auto& p : points) p.tolerance = value;
}

std::wstring Calibration::colors_command(const std::wstring& executable) const {
    if (points.empty()) throw std::invalid_argument("请先在样本上添加采样点");
    auto command = L"& " + literal(executable);
    for (const auto& p : points)
        command += L" --point" + numbers({p.x, p.y, p.expected.red, p.expected.green, p.expected.blue, p.tolerance});
    return command + L" " + literal(preview().path);
}

std::wstring Calibration::mining_command(const std::wstring& executable) const {
    if (!box) throw std::invalid_argument("请先框选矿脉模板");
    // 模板匹配使用灰度图。至少有一个灰度级的明暗差异才能可靠地区分位置。
    int low = 255000, high = 0;
    for (int y = box->y; y < box->y + box->height && high - low < 1000; ++y) {
        for (int x = box->x; x < box->x + box->width && high - low < 1000; ++x) {
            const auto& p = sample.frame.at(x, y);
            const int brightness = 299 * p.red + 587 * p.green + 114 * p.blue;
            low = std::min(low, brightness);
            high = std::max(high, brightness);
        }
    }
    if (high - low < 1000) throw std::invalid_argument("模板对比度太低，请框选有明暗变化的区域");
    return L"& " + literal(executable) + L" reference " + literal(sample.path) +
           numbers({box->x, box->y, box->width, box->height}) + L" " + literal(preview().path);
}

} // wow::calibrate 命名空间
