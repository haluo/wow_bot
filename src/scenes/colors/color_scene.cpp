#include "scenes/colors/color_scene.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace wow {

ColorScene::ColorScene(std::vector<PointRule> points, std::optional<ActionRequest> on_match)
    : points_(std::move(points)), on_match_(std::move(on_match)) {
    if (on_match_) {
        if (const auto* hold = std::get_if<KeyHold>(&*on_match_)) validate_hold(hold->duration);
    }
    if (points_.empty()) throw std::invalid_argument("判色场景至少需要一个采样点");
    for (const auto& p : points_) {
        if (p.x < 0 || p.y < 0 || p.tolerance < 0 || p.tolerance > 255)
            throw std::invalid_argument("判色场景的坐标或容差无效");
    }
}

SceneStep ColorScene::tick(const Frame& frame, SceneTime) {
    const auto result = match_points(frame, points_);
    SceneStep step;
    if (result.matched()) {
        step.target = Point{points_.front().x, points_.front().y};
        step.decision.event = "color-match";
        if (!matched_) step.decision.action = on_match_;
        matched_ = true;
    } else if (std::any_of(result.mismatches.begin(), result.mismatches.end(),
                           [](const PointMismatch& miss) { return !miss.actual; })) {
        step.target = TargetUncertain{};
        step.decision.event = "color-out-of-frame";
    } else {
        step.target = TargetAbsent{};
        step.decision.event = "color-mismatch";
        matched_ = false;
    }
    return step;
}

} // wow 命名空间
