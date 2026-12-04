#include "match_points.hpp"

#include <algorithm>
#include <cstdlib>
#include <stdexcept>

namespace wow {
namespace {

void validate_rules(const std::vector<PointRule>& rules) {
    if (rules.empty())
        throw std::invalid_argument("多点判色至少需要一个采样点");
    for (const auto& rule : rules) {
        if (rule.tolerance < 0 || rule.tolerance > 255)
            throw std::invalid_argument("颜色容差应在 0 到 255 之间");
    }
}

} // 匿名命名空间

bool matches_color(const Pixel& pixel, Rgb expected, int tolerance) {
    return std::abs(pixel.red - expected.red) <= tolerance &&
           std::abs(pixel.green - expected.green) <= tolerance &&
           std::abs(pixel.blue - expected.blue) <= tolerance;
}

MatchResult match_points(const Frame& frame, const std::vector<PointRule>& rules) {
    validate_rules(rules);
    MatchResult result;
    for (const auto& rule : rules) {
        if (!frame.contains(rule.x, rule.y)) {
            result.mismatches.push_back({rule, std::nullopt});
            continue;
        }

        const auto& pixel = frame.at(rule.x, rule.y);
        if (!matches_color(pixel, rule.expected, rule.tolerance)) {
            result.mismatches.push_back({rule, Rgb{pixel.red, pixel.green, pixel.blue}});
        }
    }
    return result;
}

std::vector<Point> find_points(const Frame& frame, Region region, const std::vector<PointRule>& pattern) {
    if (region.width <= 0 || region.height <= 0 || region.x < 0 || region.y < 0 ||
        region.x > frame.width() - region.width || region.y > frame.height() - region.height)
        throw std::out_of_range("搜索区域须为帧内的正宽高矩形");
    validate_rules(pattern);

    // 将锚点自身也计入图案边界，只遍历能完整容纳图案的位置。
    Point min_offset{0, 0}, max_offset{0, 0};
    for (const auto& rule : pattern) {
        min_offset.x = std::min(min_offset.x, rule.x);
        min_offset.y = std::min(min_offset.y, rule.y);
        max_offset.x = std::max(max_offset.x, rule.x);
        max_offset.y = std::max(max_offset.y, rule.y);
    }
    if (static_cast<std::int64_t>(max_offset.x) - min_offset.x >= region.width ||
        static_cast<std::int64_t>(max_offset.y) - min_offset.y >= region.height)
        return {};

    const int end_x = region.x + region.width - max_offset.x;
    const int end_y = region.y + region.height - max_offset.y;
    std::vector<Point> anchors;
    for (int y = region.y - min_offset.y; y < end_y; ++y) {
        for (int x = region.x - min_offset.x; x < end_x; ++x) {
            const bool matched = std::all_of(pattern.begin(), pattern.end(), [&](const PointRule& rule) {
                return matches_color(frame.at(x + rule.x, y + rule.y), rule.expected, rule.tolerance);
            });
            if (matched) anchors.push_back({x, y});
        }
    }
    return anchors;
}

} // wow 命名空间
