#include "target_selector.hpp"

#include <cmath>
#include <stdexcept>
#include <tuple>

namespace wow {

TargetSelector::TargetSelector(int class_id, float min_confidence, int tracking_radius)
    : class_id_(class_id), min_confidence_(min_confidence), tracking_radius_(tracking_radius) {
    if (class_id < 0 || !std::isfinite(min_confidence) || min_confidence < 0 ||
        min_confidence > 1 || tracking_radius < 0)
        throw std::invalid_argument("目标类别、置信度或跟踪半径无效");
}

void TargetSelector::reset() {
    previous_.reset();
    missed_once_ = false;
}

Observation TargetSelector::observe(const Frame& frame, const std::vector<Detection>& detections) {
    std::optional<Point> best;
    std::tuple<std::int64_t, float, int, int> best_rank;
    for (const auto& detection : detections) {
        const auto& box = detection.box;
        if (detection.class_id != class_id_ || !std::isfinite(detection.confidence) ||
            detection.confidence < min_confidence_ || detection.confidence > 1 ||
            box.width <= 0 || box.height <= 0 || box.x < 0 || box.y < 0 ||
            box.x > frame.width() - box.width || box.y > frame.height() - box.height)
            continue;

        Point center{box.x + box.width / 2, box.y + box.height / 2};
        std::int64_t distance = 0;
        if (previous_) {
            std::int64_t dx = center.x - previous_->x, dy = center.y - previous_->y;
            distance = dx * dx + dy * dy;
            if (distance > std::int64_t(tracking_radius_) * tracking_radius_) continue;
        }
        // 首次按置信度选取。跟踪时优先选最近的框，同分时按坐标稳定排序。
        auto rank = std::make_tuple(distance, -detection.confidence, center.y, center.x);
        if (!best || rank < best_rank) {
            best = center;
            best_rank = rank;
        }
    }
    if (best) {
        previous_ = best;
        missed_once_ = false;
        return *best;
    }
    if (previous_ && !missed_once_) {
        missed_once_ = true;
        return TargetUncertain{};
    }
    reset();
    return TargetAbsent{};
}

} // wow 命名空间
