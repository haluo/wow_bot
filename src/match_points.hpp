#pragma once

#include "frame.hpp"

#include <cstdint>
#include <optional>
#include <vector>

namespace wow {

struct Rgb {
    std::uint8_t red, green, blue;
};

// 三个颜色通道均落在给定容差内时命中。
bool matches_color(const Pixel& pixel, Rgb expected, int tolerance);

struct PointRule {
    int x, y;
    Rgb expected;
    int tolerance = 0;
};

struct PointMismatch {
    PointRule rule;
    std::optional<Rgb> actual; // 坐标越界时没有实测颜色。
};

struct MatchResult {
    std::vector<PointMismatch> mismatches;
    bool matched() const { return mismatches.empty(); }
};

// 逐通道比较，差值等于容差时命中。按规则顺序返回全部未命中点。
// 空规则或超出 0～255 的容差会抛出 std::invalid_argument。
MatchResult match_points(const Frame& frame, const std::vector<PointRule>& rules);

// 图案中的 x、y 是相对锚点的有符号偏移。锚点和全部采样点都须落在搜索区域内。
// 按从上到下、从左到右的顺序返回锚点在当前帧中的坐标，保留重叠命中。
// 区域须为帧内的正宽高矩形，否则抛出 std::out_of_range。规则要求同 match_points。
std::vector<Point> find_points(const Frame& frame, Region region, const std::vector<PointRule>& pattern);

} // wow 命名空间
