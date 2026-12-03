#include "runtime/scene_runner.hpp"

#include <utility>

namespace wow {

SceneRunner::SceneRunner(Scene& scene, ActionSink on_action)
    : scene_(scene), on_action_(std::move(on_action)) {}

void SceneRunner::start() {
    if (state_ != RunState::Stopped) return;
    scene_.reset();
    width_ = height_ = 0;
    paused_duration_ = {};
    state_ = RunState::Running;
}

void SceneRunner::pause(SceneTime now) {
    if (state_ == RunState::Running) {
        paused_at_ = now;
        state_ = RunState::Paused;
    }
}

void SceneRunner::resume(SceneTime now) {
    if (state_ == RunState::Paused) {
        paused_duration_ += now - paused_at_;
        state_ = RunState::Running;
    }
}

void SceneRunner::stop() {
    state_ = RunState::Stopped;
}

std::optional<SceneStep> SceneRunner::tick(const Frame* frame, SceneTime now) {
    if (state_ != RunState::Running) return std::nullopt;
    if (!frame) return SceneStep{};
    if (width_ && (width_ != frame->width() || height_ != frame->height()))
        scene_.reset();
    width_ = frame->width();
    height_ = frame->height();
    auto step = scene_.tick(*frame, now - paused_duration_);
    if (step.decision.action && on_action_) on_action_(*step.decision.action);
    return step;
}

} // wow 命名空间
