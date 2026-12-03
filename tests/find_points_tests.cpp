#include "match_points.hpp"

#include <cstdio>
#include <limits>
#include <stdexcept>

namespace {

void check(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

void test_patterns_in_subregion() {
    wow::Frame frame(9, 7);
    const wow::Region region{1, 1, 7, 5};
    const std::vector<wow::PointRule> pattern{
        {-1, 0, {80, 20, 10}},
        {0, 0, {200, 100, 40}, 2},
        {0, 1, {30, 60, 90}}
    };
    auto paint = [&](int x, int y, wow::Pixel pixel) {
        frame.data()[y * frame.width() + x] = pixel;
    };
    auto stamp = [&](int x, int y) {
        paint(x - 1, y, {10, 20, 80, 0});
        paint(x, y, {38, 101, 202, 0});
        paint(x, y + 1, {90, 60, 30, 0});
    };
    stamp(2, 1);
    stamp(6, 1);
    stamp(7, 4);
    stamp(4, 3);
    paint(4, 3, {38, 101, 203, 0}); // 红色通道比允许的上限再高 1。
    stamp(1, 4); // 左侧采样点落在搜索区域外，但仍在帧内。

    const auto hits = wow::find_points(frame, region, pattern);
    check(hits.size() == 3, "应只返回三个完整命中的图案");
    check(hits[0].x == 2 && hits[0].y == 1 && hits[1].x == 6 && hits[1].y == 1 &&
          hits[2].x == 7 && hits[2].y == 4, "边缘锚点应按行排列，并使用当前帧的坐标");

    paint(2, 2, {}); // 锚点颜色仍匹配，但下方采样点已经消失。
    check(wow::find_points(frame, {1, 1, 2, 2}, pattern).empty(), "部分采样点命中应返回空结果");
}

void test_offsets_and_overlap() {
    wow::Frame frame(4, 2);
    const wow::Region region{0, 0, 4, 2};
    const auto hits = wow::find_points(frame, region, {{1, -1, {}}, {2, 0, {}}});
    check(hits.size() == 2 && hits[0].x == 0 && hits[0].y == 1 &&
          hits[1].x == 1 && hits[1].y == 1, "无原点采样的图案也应保留相邻的重叠命中");
    const auto single = wow::find_points(frame, {3, 1, 1, 1}, {{0, 0, {}}});
    check(single.size() == 1 && single[0].x == 3 && single[0].y == 1, "单像素搜索应能命中右下角");
    const int low = std::numeric_limits<int>::min();
    const int high = std::numeric_limits<int>::max();
    check(wow::find_points(frame, region, {{low, 0, {}}, {high, 0, {}}}).empty(),
          "横向偏移跨度超出整数范围时应返回空结果");
    check(wow::find_points(frame, region, {{0, low, {}}}).empty(),
          "纵向偏移过大时应返回空结果");
}

void test_invalid_input() {
    wow::Frame frame(2, 2);
    const wow::Region full{0, 0, 2, 2};
    const std::vector<wow::Region> invalid_regions{
        {-1, 0, 1, 1}, {0, -1, 1, 1}, {0, 0, 0, 1}, {0, 0, 1, -1},
        {1, 0, std::numeric_limits<int>::max(), 1}, {0, 1, 1, 2}
    };
    for (const auto& region : invalid_regions) {
        try {
            wow::find_points(frame, region, {{0, 0, {}}});
        } catch (const std::out_of_range&) {
            continue;
        }
        throw std::runtime_error("应拒绝越界或空搜索区域");
    }
    const std::vector<std::vector<wow::PointRule>> invalid_patterns{
        {}, {{0, 0, {}, -1}}, {{8, 8, {}}, {0, 0, {}, 256}}
    };
    for (const auto& pattern : invalid_patterns) {
        try {
            wow::find_points(frame, full, pattern);
        } catch (const std::invalid_argument&) {
            continue;
        }
        throw std::runtime_error("应拒绝空图案以及包含非法容差的图案");
    }
}

} // 匿名命名空间

int main() {
    try {
        test_patterns_in_subregion();
        test_offsets_and_overlap();
        test_invalid_input();
        return 0;
    } catch (const std::exception& error) {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
}
