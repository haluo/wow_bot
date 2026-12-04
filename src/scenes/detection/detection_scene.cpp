#include "scenes/detection/detection_scene.hpp"

#include <utility>

namespace wow {

DetectionScene::DetectionScene(TargetObserver observer) : observer_(std::move(observer)) {}

void DetectionScene::reset() {
    observer_.reset();
    controller_.stop();
    controller_.start();
}

SceneStep DetectionScene::tick(const Frame& frame, SceneTime now) {
    auto step = observer_.observe(frame);
    const auto result = controller_.tick(step.target, now);
    if (const auto* click = std::get_if<ClickRequest>(&result)) step.decision.action = *click;
    else if (std::holds_alternative<TargetDisappeared>(result)) step.decision.event = "confirmed";
    else if (std::holds_alternative<ConfirmationTimedOut>(result)) step.decision.event = "timeout";
    return step;
}

} // wow 命名空间
