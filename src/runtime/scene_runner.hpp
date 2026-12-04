#pragma once

#include "runtime/action_executor.hpp"
#include "navigation/guidance.hpp"

#include <chrono>
#include <functional>
#include <optional>
#include <string_view>

namespace wow {

struct SceneDecision {
    std::optional<ActionRequest> action;
    std::string_view event; // 场景提供静态事件名，用于记录本轮转移的原因。
    bool cancel_active = false; // 本帧已不足以支持正在执行的按住动作。
};

struct SceneStep {
    std::vector<Detection> candidates;
    Observation target = FrameUnavailable{};
    SceneDecision decision;
    std::optional<Guidance> guidance;
};

class Scene {
public:
    virtual ~Scene() = default;
    virtual void reset() = 0;
    virtual void interrupt() {} // 暂停或缺帧时，放弃依赖连续观测的证据。
    virtual SceneStep tick(const Frame& frame, SceneTime now) = 0;
};

class SceneRunner {
public:
    // 保留点击观察回调。需要接收全部动作并管理按键释放的宿主传入 ActionExecutor。
    using ActionSink = std::function<void(const ClickRequest&)>;
    explicit SceneRunner(Scene& scene, ActionSink on_action = {});
    SceneRunner(Scene& scene, ActionExecutor& executor);
    ~SceneRunner();
    SceneRunner(const SceneRunner&) = delete;
    SceneRunner& operator=(const SceneRunner&) = delete;
    void start();
    void pause(SceneTime now);
    void resume(SceneTime now);
    void stop();

    // 时间须单调。空帧表示采集失败，暂停或停止时返回空结果。
    std::optional<SceneStep> tick(const Frame* frame, SceneTime now);
private:
    Scene& scene_;
    ActionSink on_action_;
    ActionExecutor* executor_ = nullptr;
    RunState state_ = RunState::Stopped;
    SceneTime paused_at_{};
    SceneTime::duration paused_duration_{};
    int width_ = 0, height_ = 0;
};

} // wow 命名空间
