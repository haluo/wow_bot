#pragma once

#include "frame.hpp"
#include <cmath>

namespace wow {

struct Direction { double x, y; };
struct Guidance { double distance_px, turn_degrees; };

// 屏幕的 Y 轴向下。右转为正，正后方统一选右转。
inline double signed_angle(Direction from, Direction to) {
    const double cross = from.x * to.y - from.y * to.x;
    const double dot = from.x * to.x + from.y * to.y;
    if (cross == 0 && dot < 0) return 180.0;
    return std::atan2(cross, dot) * (180.0 / 3.14159265358979323846);
}

// 调用者须先取得非零朝向。目标与玩家重合时已到达。
inline Guidance guidance(Point player, Direction heading, Point target) {
    const Direction offset{double(target.x) - player.x, double(target.y) - player.y};
    const double distance = std::hypot(offset.x, offset.y);
    return {distance, distance == 0 ? 0.0 : signed_angle(heading, offset)};
}

} // wow 命名空间
