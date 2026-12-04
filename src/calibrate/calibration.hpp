#pragma once

#include "match_points.hpp"

namespace wow::calibrate {

struct Image {
    Frame frame;
    std::wstring path;
};

struct Calibration {
    Image sample;
    std::optional<Image> comparison;
    std::vector<PointRule> points;
    std::optional<Region> box;
    int tolerance = 0;

    const Image& preview() const { return comparison ? *comparison : sample; }
    void add_point(Point p);
    void set_tolerance(int value);
    std::wstring colors_command(const std::wstring& executable) const;
    std::wstring mining_command(const std::wstring& executable) const;
};

// 两端均为图像内的像素，反向拖动得到同一个矩形。
Region selection(Point first, Point last);

} // wow::calibrate 命名空间
