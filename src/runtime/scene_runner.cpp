#include "runtime/scene_runner.hpp"

#include <utility>
#include <cstdio>

namespace wow {

SceneRunner::SceneRunner(Scene& scene, ActionSink on_action)
    : scene_(scene), on_action_(std::move(on_action)) {}

SceneRunner::SceneRunner(Scene& scene, ActionExecutor& executor)
    : scene_(scene), executor_(&executor) {}

SceneRunner::~SceneRunner() {
    try { stop(); }
    catch (const std::exception& error) { std::fprintf(stderr, "退出时释放输入失败：%s\n", error.what()); }
}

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
        if (executor_) executor_->cancel();
        scene_.interrupt();
    }
}

void SceneRunner::resume(SceneTime now) {
    if (state_ == RunState::Paused) {
        paused_duration_ += now - paused_at_;
        state_ = RunState::Running;
    }
}

void SceneRunner::stop() {
    if (executor_ && state_ != RunState::Stopped) executor_->cancel();
    state_ = RunState::Stopped;
}

std::optional<SceneStep> SceneRunner::tick(const Frame* frame, SceneTime now) {
    if (state_ != RunState::Running) return std::nullopt;
    if (!frame) {
        if (executor_) executor_->cancel();
        scene_.interrupt();
        return SceneStep{};
    }
    if (executor_) executor_->advance(now);
    if (width_ && (width_ != frame->width() || height_ != frame->height())) {
        if (executor_) executor_->cancel();
        scene_.reset();
    }
    width_ = frame->width();
    height_ = frame->height();
    auto step = scene_.tick(*frame, now - paused_duration_);
    if (step.decision.cancel_active && executor_) executor_->cancel();
    if (step.decision.action) {
        const auto& action = *step.decision.action;
        if (executor_) executor_->submit(action, now);
        if (on_action_) {
            if (const auto* click = std::get_if<ClickRequest>(&action)) on_action_(*click);
        }
    }
    return step;
}

} // wow 命名空间
