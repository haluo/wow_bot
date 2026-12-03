#include "controller.hpp"

#include <stdexcept>

namespace wow {

Controller::Controller(Clock::duration confirmation_timeout)
    : confirmation_timeout_(confirmation_timeout) {
    if (confirmation_timeout <= Clock::duration::zero())
        throw std::invalid_argument("确认时限必须大于零");
}

void Controller::start() {
    if (run_state_ == RunState::Stopped)
        run_state_ = RunState::Running;
}

void Controller::stop() {
    run_state_ = RunState::Stopped;
    phase_ = Phase::WaitingForTarget;
}

void Controller::pause(Clock::time_point now) {
    if (run_state_ == RunState::Running) {
        paused_at_ = now;
        run_state_ = RunState::Paused;
    }
}

void Controller::resume(Clock::time_point now) {
    if (run_state_ == RunState::Paused) {
        if (phase_ == Phase::WaitingForConfirmation)
            requested_at_ += now - paused_at_;
        run_state_ = RunState::Running;
    }
}

TickResult Controller::tick(const Observation& observation, Clock::time_point now) {
    if (run_state_ != RunState::Running || std::holds_alternative<FrameUnavailable>(observation) ||
        std::holds_alternative<TargetUncertain>(observation))
        return {};

    const auto* position = std::get_if<Point>(&observation);
    if (phase_ == Phase::WaitingForConfirmation) {
        if (now - requested_at_ >= confirmation_timeout_) {
            phase_ = position ? Phase::WaitingForClear : Phase::WaitingForTarget;
            return ConfirmationTimedOut{};
        }
        if (!position) {
            phase_ = Phase::WaitingForTarget;
            return TargetDisappeared{};
        }
        return {};
    }

    if (!position) {
        phase_ = Phase::WaitingForTarget;
    } else if (phase_ == Phase::WaitingForTarget) {
        phase_ = Phase::WaitingForConfirmation;
        requested_at_ = now;
        return ClickRequest{*position};
    }
    return {};
}

} // wow 命名空间
