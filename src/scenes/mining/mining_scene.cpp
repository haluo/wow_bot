#include "scenes/mining/mining_scene.hpp"

#include <stdexcept>
#include <utility>

namespace wow {

MiningScene::MiningScene(TargetObserver ore, MiningConfig config)
    : ore_(std::move(ore)), config_(std::move(config)) {
    if (config_.timeout <= SceneTime::duration::zero())
        throw std::invalid_argument("采矿确认时限必须大于零");
    for (const auto& point : config_.completion_points) {
        if (point.x < 0 || point.y < 0 || point.tolerance < 0 || point.tolerance > 255)
            throw std::invalid_argument("采矿完成提示的采样点或容差无效");
    }
}

void MiningScene::reset() {
    ore_.reset();
    phase_ = Phase::Searching;
    ore_cleared_ = false;
}

std::optional<bool> MiningScene::observe_completion(const Frame& frame) const {
    if (config_.completion_points.empty()) return std::nullopt;
    for (const auto& point : config_.completion_points)
        if (!frame.contains(point.x, point.y)) return std::nullopt;
    return match_points(frame, config_.completion_points).matched();
}

SceneStep MiningScene::tick(const Frame& frame, SceneTime now) {
    auto step = ore_.observe(frame, config_.excluded);
    step.decision = decide(step.target, observe_completion(frame), now);
    return step;
}

SceneDecision MiningScene::decide(const Observation& ore, std::optional<bool> completion, SceneTime now) {
    const bool absent = std::holds_alternative<TargetAbsent>(ore);
    if (phase_ == Phase::AwaitingResult) {
        ore_cleared_ = ore_cleared_ || absent;
        const bool expired = now - requested_at_ >= config_.timeout;
        if (expired || completion.value_or(false)) {
            phase_ = ore_cleared_ ? Phase::Searching : Phase::WaitingForClear;
            return {{}, expired ? "mining-timeout" : "mining-complete"};
        }
        return {{}, "awaiting-mining-result"};
    }
    if (phase_ == Phase::WaitingForClear) {
        if (absent) phase_ = Phase::Searching;
        return {{}, "waiting-for-ore-clear"};
    }
    const auto* position = std::get_if<Point>(&ore);
    if (!position) return {};
    // 先看到完成提示消退，再开启新一轮，避免沿用上次拾取提示。
    if (!config_.completion_points.empty() && (!completion || *completion))
        return {{}, completion ? "waiting-for-signal-clear" : "signal-out-of-frame"};
    phase_ = Phase::AwaitingResult;
    ore_cleared_ = false;
    requested_at_ = now;
    return {ClickRequest{*position, MouseButton::Right}, "mining-interact"};
}

} // wow 命名空间
