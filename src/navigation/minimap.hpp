#pragma once

#include "match_points.hpp"
#include "navigation/guidance.hpp"

namespace wow {

struct MapColor { Rgb rgb; int tolerance; };
struct MinimapConfig {
    Region area{};
    Point player{};
    int tip_inner = 0, tip_outer = 0;
    MapColor tip{}, ore{};
    int max_icon_span = 12;
};

struct MinimapReading {
    bool in_frame = false;
    std::optional<Direction> heading;
    std::vector<Point> markers;
};

class MinimapObserver {
public:
    explicit MinimapObserver(MinimapConfig config);
    MinimapReading observe(const Frame& frame) const;
private:
    MinimapConfig config_;
};

} // wow 命名空间
