#pragma once

#include "interaction.hpp"

#include <chrono>
#include <functional>
#include <optional>
#include <string_view>

namespace wow {

using SceneTime = std::chrono::steady_clock::time_point;

struct SceneDecision {
    std::optional<ClickRequest> action;
    std::string_view event; // 场景提供静态事件名，用于记录本轮转移的原因。
};

struct SceneStep {
    std::vector<Detection> candidates;
    Observation target = FrameUnavailable{};
    SceneDecision decision;
};

class Scene {
public:
    virtual ~Scene() = default;
    virtual void reset() = 0;
    virtual SceneStep tick(const Frame& frame, SceneTime now) = 0;
};

class SceneRunner {
public:
    using ActionSink = std::function<void(const ClickRequest&)>;
    explicit SceneRunner(Scene& scene, ActionSink on_action = {});
    void start();
    void pause(SceneTime now);
    void resume(SceneTime now);
    void stop();

    // 时间须单调。空帧表示采集失败，暂停或停止时返回空结果。
    std::optional<SceneStep> tick(const Frame* frame, SceneTime now);
private:
    Scene& scene_;
    ActionSink on_action_;
    RunState state_ = RunState::Stopped;
    SceneTime paused_at_{};
    SceneTime::duration paused_duration_{};
    int width_ = 0, height_ = 0;
};

} // wow 命名空间
