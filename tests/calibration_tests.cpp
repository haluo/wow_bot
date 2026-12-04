#include "calibrate/calibration.hpp"
#include <cstdio>
#include <stdexcept>

namespace {
using namespace wow;
using namespace wow::calibrate;

void check(bool condition, const char* error) {
    if (!condition) throw std::runtime_error(error);
}

void verify() {
    Calibration data{{Frame(4, 3), L"C:\\样本 O'Brien.bmp"}};
    data.sample.frame.data()[6] = {119, 159, 29, 0};
    data.add_point({2, 1});
    data.add_point({2, 1});
    data.add_point({0, 0});
    check(data.points.size() == 2 && match_points(data.preview().frame, data.points).matched(),
          "取色应使用原始 RGB 并合并重复坐标");
    data.comparison = Image{data.sample.frame, L"C:\\验证 $(1).bmp"};
    data.comparison->frame.data()[6].green += 8;
    check(match_points(data.preview().frame, data.points).mismatches.size() == 1, "验证帧须与原始颜色比较");
    data.set_tolerance(8);
    check(match_points(data.preview().frame, data.points).matched(), "所有采样点应采用新的容差");
    check(data.colors_command(L"C:\\工 具\\wow_colors.exe") ==
          L"& 'C:\\工 具\\wow_colors.exe' --point 2 1 29 159 119 8 --point 0 0 0 0 0 8 'C:\\验证 $(1).bmp'",
          "判色命令应保留原始颜色并读取验证帧");
    data.box = selection({3, 2}, {1, 1});
    check(data.mining_command(L"wow_mining.exe") ==
          L"& 'wow_mining.exe' reference 'C:\\样本 O''Brien.bmp' 1 1 3 2 'C:\\验证 $(1).bmp'",
          "模板命令须使用原样本和包含两个端点的框");
    data.comparison = Image{Frame(1, 1), L"小图.bmp"};
    auto mismatches = match_points(data.preview().frame, data.points).mismatches;
    check(mismatches.size() == 1 && !mismatches[0].actual, "较小的验证帧应报告越界");
    data.comparison.reset();
    check(match_points(data.preview().frame, data.points).matched(), "返回样本应恢复原画面");
    data.box = selection({0, 0}, {1, 0});
    try { data.mining_command(L"wow_mining.exe"); }
    catch (const std::invalid_argument&) { return; }
    throw std::runtime_error("纯色区域应提示重新框选");
}
} // 匿名命名空间

int main() {
    try { verify(); }
    catch (const std::exception& e) { std::fprintf(stderr, "%s\n", e.what()); return 1; }
    return 0;
}
