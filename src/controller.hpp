#pragma once

#include "match_points.hpp"

#include <chrono>
#include <variant>

namespace wow {

struct FrameUnavailable {};
struct TargetAbsent {};
struct TargetUncertain {}; // 有画面，但暂时无法确认上一帧的目标是否已经消失。
// Point 表示已找到目标，坐标相对于本次识别的帧。
using Observation = std::variant<FrameUnavailable, TargetAbsent, Point, TargetUncertain>;

struct ClickRequest {
    Point position;
};
struct TargetDisappeared {};
struct ConfirmationTimedOut {};
// 每轮最多产生一个事件。std::monostate 表示本轮无需处理。
using TickResult = std::variant<std::monostate, ClickRequest, TargetDisappeared, ConfirmationTimedOut>;

class Controller {
public:
    using Clock = std::chrono::steady_clock;
    enum class RunState { Stopped, Running, Paused };

    // 确认时限必须大于零。创建后处于停止状态，首次 start 后开始接受观察。
    explicit Controller(Clock::duration confirmation_timeout);
    RunState run_state() const { return run_state_; }

    void start();
    void stop();
    // 显式暂停会冻结确认计时。所有时间参数应来自同一条单调递增的时间线。
    void pause(Clock::time_point now);
    void resume(Clock::time_point now);

    // 采集失败时跳过本轮。下一份有效观察到达时，达到时限则报告超时。
    // 目标持续可见期间只请求一次点击，观测到消失后才允许下一次请求。
    TickResult tick(const Observation& observation, Clock::time_point now);

private:
    enum class Phase { WaitingForTarget, WaitingForConfirmation, WaitingForClear };
    Clock::duration confirmation_timeout_;
    RunState run_state_ = RunState::Stopped;
    Phase phase_ = Phase::WaitingForTarget;
    Clock::time_point requested_at_{};
    Clock::time_point paused_at_{};
};

} // wow 命名空间
