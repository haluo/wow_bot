#include "scenes/navigation/navigation_scene.hpp"

#include <algorithm>
#include <limits>
#include <stdexcept>
#include <utility>

namespace wow {
namespace {
constexpr int failure_limit = 3;
constexpr double turn_progress_degrees = 3;

double separation(Point a, Point b) { return std::hypot(double(a.x) - b.x, double(a.y) - b.y); }
} // 匿名命名空间

NavigationScene::NavigationScene(NavigationConfig config, std::unique_ptr<Scene> on_arrival)
    : config_(config), observer_(config.map), on_arrival_(std::move(on_arrival)) {
    if (config.arrival_px <= 0 || config.aligned_degrees <= 0 || config.aligned_degrees >= 90 ||
        config.progress_px <= 0 || config.track_px < config.progress_px)
        throw std::invalid_argument("到达距离和进展阈值须为正数，跟踪半径须覆盖进展阈值，对准角须在 1 到 89 度之间");
    validate_hold(config.turn);
    validate_hold(config.forward);
}

void NavigationScene::reset() {
    target_.reset();
    intent_.reset();
    pulse_.reset();
    near_frames_ = failed_turns_ = failed_moves_ = 0;
    arrived_ = false;
    if (on_arrival_) on_arrival_->reset();
}

int& NavigationScene::failures(GameKey key) {
    return key == GameKey::MoveForward ? failed_moves_ : failed_turns_;
}

void NavigationScene::interrupt() {
    if (pulse_) ++failures(pulse_->key);
    pulse_.reset();
    intent_.reset();
    near_frames_ = 0;
    if (arrived_ && on_arrival_) on_arrival_->interrupt();
}

Observation NavigationScene::track(const std::vector<Point>& markers) const {
    // 首次选唯一最近矿点，锁定后只接受上一位置附近唯一的候选。
    const Point origin = target_.value_or(config_.map.player);
    double nearest = std::numeric_limits<double>::infinity(), second = nearest;
    std::optional<Point> best;
    for (Point p : markers) {
        const double d = separation(p, origin);
        if (target_ && d > config_.track_px) continue;
        if (d < nearest) { second = nearest; nearest = d; best = p; }
        else second = std::min(second, d);
    }
    if (!best) return TargetAbsent{};
    if ((target_ && std::isfinite(second)) || second - nearest <= config_.progress_px) return TargetUncertain{};
    return *best;
}

SceneDecision NavigationScene::verify(Guidance current, Direction heading) {
    auto& pulse = *pulse_;
    bool progressed;
    const bool forward = pulse.key == GameKey::MoveForward;
    if (forward) {
        progressed = pulse.before.distance_px - current.distance_px >= config_.progress_px;
    } else {
        const double rotation = signed_angle(pulse.heading, heading) * (pulse.key == GameKey::TurnRight ? 1 : -1);
        const double gain = std::abs(pulse.before.turn_degrees) - std::abs(current.turn_degrees);
        progressed = rotation > 0 && (gain >= turn_progress_degrees ||
                                      std::abs(current.turn_degrees) <= config_.aligned_degrees);
    }
    if (!pulse.first_check.has_value()) {
        pulse.first_check = progressed;
        return {{}, "nav-checking"};
    }
    progressed = progressed && *pulse.first_check;
    auto& count = failures(pulse.key);
    count = progressed ? 0 : count + 1;
    pulse_.reset();
    if (count >= failure_limit) return {{}, "nav-stalled", true};
    if (!progressed) return {{}, "nav-no-progress"};
    return {{}, forward ? "nav-move-confirmed" : "nav-turn-confirmed"};
}

SceneDecision NavigationScene::approach(Guidance current, Direction heading, SceneTime now) {
    if (current.distance_px <= config_.arrival_px) {
        intent_.reset();
        arrived_ = ++near_frames_ >= 2;
        if (arrived_) pulse_.reset();
        else if (pulse_) {
            // 单帧进入半径先松键，若下一帧又在外面，仍须验证上次动作。
            pulse_->released = true;
            pulse_->first_check.reset();
        }
        return {{}, arrived_ ? "nav-arrived" : "nav-check-arrival", true};
    }
    near_frames_ = 0;
    const GameKey desired = std::abs(current.turn_degrees) <= config_.aligned_degrees ? GameKey::MoveForward :
                            current.turn_degrees > 0 ? GameKey::TurnRight : GameKey::TurnLeft;
    if (pulse_) {
        if (!pulse_->released) {
            if (now < pulse_->release && desired == pulse_->key) return {{}, "nav-holding"};
            // 本帧可能采于实际松键之前，从下一帧开始验证。
            pulse_->released = true;
            return {{}, "nav-release", true};
        }
        return verify(current, heading);
    }
    if (intent_ != desired) {
        intent_ = desired;
        return {{}, "nav-acquiring"};
    }
    intent_.reset();
    const auto duration = desired == GameKey::MoveForward ? config_.forward : config_.turn;
    pulse_ = Pulse{desired, current, heading, now + duration, false, {}};
    return {KeyHold{desired, duration}, desired == GameKey::MoveForward ? "nav-forward" : "nav-turn"};
}

SceneStep NavigationScene::tick(const Frame& frame, SceneTime now) {
    if (arrived_ && on_arrival_) return on_arrival_->tick(frame, now);
    SceneStep step;
    const auto map = observer_.observe(frame);
    if (map.in_frame) step.target = track(map.markers);
    const auto* point = std::get_if<Point>(&step.target);
    if (point && map.heading) step.guidance = guidance(config_.map.player, *map.heading, *point);
    if (arrived_) step.decision = {{}, "nav-arrived"};
    else if (failed_turns_ >= failure_limit || failed_moves_ >= failure_limit)
        step.decision = {{}, "nav-stalled", true};
    else if (!step.guidance) {
        interrupt();
        const char* event = !map.in_frame ? "nav-map-unavailable" : !point ?
            (std::holds_alternative<TargetAbsent>(step.target) ? "nav-target-lost" : "nav-target-ambiguous") :
            "nav-heading-unknown";
        step.decision = {{}, event, true};
    } else {
        target_ = *point;
        step.decision = approach(*step.guidance, *map.heading, now);
    }
    return step;
}

} // wow 命名空间
