#include "match_points.hpp"

#include <cstdio>
#include <stdexcept>

namespace {

void check(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

void test_matching() {
    wow::Frame frame(3, 2);
    // 帧内字节按蓝、绿、红排列，两个像素的保留字节故意取不同的非零值。
    frame.data()[0] = {10, 100, 240, 17};
    frame.data()[5] = {250, 50, 2, 23};
    const std::vector<wow::PointRule> rules{
        {0, 0, {248, 92, 18}, 8},
        {2, 1, {2, 50, 250}}
    };
    check(wow::match_points(frame, rules).matched(), "等于容差的点和精确匹配点应同时命中");

    // 同一份规则用于另一状态，第二个点只有绿色通道相差 1。
    frame.data()[5].green = 51;
    const auto result = wow::match_points(frame, rules);
    check(!result.matched() && result.mismatches.size() == 1, "零容差应检出单个通道的变化");
    const auto& miss = result.mismatches.front();
    check(miss.rule.x == 2 && miss.rule.y == 1 && miss.rule.tolerance == 0 &&
          miss.rule.expected.red == 2 && miss.rule.expected.green == 50 && miss.rule.expected.blue == 250,
          "失败详情中的规则错误");
    check(miss.actual && miss.actual->red == 2 && miss.actual->green == 51 && miss.actual->blue == 250,
          "失败详情应使用实际 RGB 颜色");
}

void test_diagnostics() {
    wow::Frame frame(1, 1);
    frame.data()[0] = {255, 100, 0, 0};
    const wow::Rgb expected{0, 100, 255};
    const auto result = wow::match_points(frame, {
        {-1, 0, expected}, {0, 0, {9, 100, 255}, 8}, {1, 0, expected},
        {0, 0, {0, 100, 246}, 8}, {0, -1, expected}, {0, 1, expected},
        {0, 0, {255, 100, 0}, 255}
    });
    const auto& misses = result.mismatches;
    check(misses.size() == 6, "应收集全部失败点，并允许 255 的最大色差");
    check(misses[0].rule.x == -1 && !misses[0].actual &&
          misses[2].rule.x == 1 && !misses[2].actual &&
          misses[4].rule.y == -1 && !misses[4].actual &&
          misses[5].rule.y == 1 && !misses[5].actual, "四条边越界时应记录坐标并留空实际颜色");
    check(misses[1].actual && misses[1].rule.expected.red == 9 &&
          misses[3].actual && misses[3].rule.expected.blue == 246, "色差超过容差 1 时应按输入顺序记录");
    check(!wow::match_points(frame, {{0, 0, {255, 100, 0}, 254}}).matched(),
          "色差为 255 时应保留完整差值");
}

void test_invalid_rules() {
    wow::Frame frame(1, 1);
    auto expect_invalid = [&](const std::vector<wow::PointRule>& rules) {
        try {
            wow::match_points(frame, rules);
        } catch (const std::invalid_argument&) {
            return;
        }
        throw std::runtime_error("应拒绝空规则和非法容差");
    };
    expect_invalid({});
    expect_invalid({{0, 0, {}, -1}});
    expect_invalid({{0, 0, {}, 256}});
}

} // 匿名命名空间

int main() {
    try {
        test_matching();
        test_diagnostics();
        test_invalid_rules();
        return 0;
    } catch (const std::exception& error) {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
}
