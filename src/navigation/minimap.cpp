#include "navigation/minimap.hpp"

#include <algorithm>
#include <stdexcept>

namespace wow {
namespace {

// 八邻域连通块代表一个图标，忽略孤立噪点、大色块和被标定框截断的图标。
std::vector<Point> marker_centers(Region area, std::vector<unsigned char>& mask, int max_span) {
    std::vector<Point> markers;
    std::vector<int> queue;
    for (int start = 0; start < static_cast<int>(mask.size()); ++start) {
        if (!mask[start]) continue;
        queue.assign(1, start);
        mask[start] = 0;
        int left = area.width, right = 0, top = area.height, bottom = 0;
        long long sum_x = 0, sum_y = 0;
        for (std::size_t i = 0; i < queue.size(); ++i) {
            const int x = queue[i] % area.width, y = queue[i] / area.width;
            left = std::min(left, x); right = std::max(right, x);
            top = std::min(top, y); bottom = std::max(bottom, y);
            sum_x += x; sum_y += y;
            for (int ny = std::max(0, y - 1); ny <= std::min(area.height - 1, y + 1); ++ny) {
                for (int nx = std::max(0, x - 1); nx <= std::min(area.width - 1, x + 1); ++nx) {
                    const int index = ny * area.width + nx;
                    if (mask[index]) {
                        mask[index] = 0;
                        queue.push_back(index);
                    }
                }
            }
        }
        const auto count = static_cast<long long>(queue.size());
        if (count >= 2 && right - left < max_span && bottom - top < max_span &&
            left > 0 && top > 0 && right < area.width - 1 && bottom < area.height - 1)
            markers.push_back({area.x + static_cast<int>((sum_x + count / 2) / count),
                               area.y + static_cast<int>((sum_y + count / 2) / count)});
    }
    return markers;
}

} // 匿名命名空间

MinimapObserver::MinimapObserver(MinimapConfig c) : config_(c) {
    const auto& a = c.area;
    const long long x = static_cast<long long>(c.player.x) - a.x, y = static_cast<long long>(c.player.y) - a.y;
    if (a.x < 0 || a.y < 0 || a.width <= 0 || a.height <= 0 || c.tip_inner <= 0 || c.tip_outer < c.tip_inner ||
        x < c.tip_outer || y < c.tip_outer || x + c.tip_outer >= a.width || y + c.tip_outer >= a.height)
        throw std::invalid_argument("小地图须完整包含玩家中心和箭尖采样环，半径须为正数");
    if (c.max_icon_span < 2 || c.tip.tolerance < 0 || c.tip.tolerance > 255 ||
        c.ore.tolerance < 0 || c.ore.tolerance > 255)
        throw std::invalid_argument("图标宽高上限至少为 2，颜色容差须在 0 到 255 之间");
}

MinimapReading MinimapObserver::observe(const Frame& frame) const {
    MinimapReading reading;
    const auto& c = config_;
    const Region a = c.area;
    if (a.x > frame.width() - a.width || a.y > frame.height() - a.height) return reading;
    reading.in_frame = true;
    std::vector<unsigned char> mask(static_cast<std::size_t>(a.width) * a.height);
    std::vector<Direction> tip_rays;
    Direction sum{};
    const double inner2 = double(c.tip_inner) * c.tip_inner, outer2 = double(c.tip_outer) * c.tip_outer;
    for (int y = 0; y < a.height; ++y) {
        for (int x = 0; x < a.width; ++x) {
            const auto& p = frame.at(a.x + x, a.y + y);
            mask[y * a.width + x] = matches_color(p, c.ore.rgb, c.ore.tolerance);
            const double dx = a.x + x - c.player.x, dy = a.y + y - c.player.y;
            const double r2 = dx * dx + dy * dy;
            if (r2 < inner2 || r2 > outer2 || !matches_color(p, c.tip.rgb, c.tip.tolerance)) continue;
            const double r = std::sqrt(r2);
            tip_rays.push_back({dx / r, dy / r});
            sum.x += dx / r; sum.y += dy / r;
        }
    }
    const double length = std::hypot(sum.x, sum.y);
    if (length > 0) {
        const Direction heading{sum.x / length, sum.y / length};
        // 任一命中像素偏离均值超过 35 度，说明环内同时看到了其他方向的颜色。
        if (std::all_of(tip_rays.begin(), tip_rays.end(), [&](Direction ray) {
                return ray.x * heading.x + ray.y * heading.y >= 0.8191520443;
            })) reading.heading = heading;
    }
    reading.markers = marker_centers(a, mask, c.max_icon_span);
    return reading;
}

} // wow 命名空间
