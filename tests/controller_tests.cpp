#include "controller.hpp"

#include <cstdio>
#include <stdexcept>

namespace {

using namespace std::chrono_literals;
using wow::Controller;
constexpr Controller::Clock::time_point start_time{};
constexpr wow::Point target{120, 80};

void check(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

void expect_idle(const wow::TickResult& result) {
    check(std::holds_alternative<std::monostate>(result), "本轮应无动作或确认事件");
}

void expect_click(const wow::TickResult& result, wow::Point expected) {
    const auto* click = std::get_if<wow::ClickRequest>(&result);
    check(click && click->position.x == expected.x && click->position.y == expected.y,
          "应在观察到的帧坐标请求一次点击");
}

void test_confirmation() {
    Controller controller(100ms);
    controller.start();
    expect_idle(controller.tick(wow::TargetAbsent{}, start_time));
    expect_idle(controller.tick(wow::FrameUnavailable{}, start_time));
    expect_click(controller.tick(target, start_time), target);
    for (int frame = 1; frame <= 30; ++frame)
        expect_idle(controller.tick(target, start_time + frame * 1ms));
    expect_idle(controller.tick(wow::FrameUnavailable{}, start_time + 50ms));
    const auto confirmed = controller.tick(wow::TargetAbsent{}, start_time + 99ms);
    check(std::holds_alternative<wow::TargetDisappeared>(confirmed), "只有有效帧中的消失才确认动作");
    expect_idle(controller.tick(wow::TargetAbsent{}, start_time + 100ms));
    const wow::Point next{20, 10};
    expect_click(controller.tick(next, start_time + 101ms), next);
}

void test_timeout() {
    Controller controller(100ms);
    controller.start();
    expect_click(controller.tick(target, start_time), target);
    expect_idle(controller.tick(target, start_time + 99ms));
    const auto timeout = controller.tick(target, start_time + 100ms);
    check(std::holds_alternative<wow::ConfirmationTimedOut>(timeout), "达到时限时应报告一次超时");
    expect_idle(controller.tick(wow::FrameUnavailable{}, start_time + 105ms));
    expect_idle(controller.tick(target, start_time + 110ms));
    expect_idle(controller.tick(wow::TargetAbsent{}, start_time + 115ms));
    expect_click(controller.tick(target, start_time + 120ms), target);

    // 丢帧跨过时限，恢复后第一次看到消失时，已无法确认目标是何时消失的。
    expect_idle(controller.tick(wow::FrameUnavailable{}, start_time + 230ms));
    const auto late = controller.tick(wow::TargetAbsent{}, start_time + 240ms);
    check(std::holds_alternative<wow::ConfirmationTimedOut>(late), "过期后看到消失应报告超时");
    expect_click(controller.tick(target, start_time + 250ms), target);
}

void test_lifecycle() {
    Controller controller(100ms);
    check(controller.run_state() == Controller::RunState::Stopped, "初始状态应为停止");
    controller.resume(start_time);
    expect_idle(controller.tick(target, start_time));
    controller.start();
    expect_click(controller.tick(target, start_time), target);
    controller.pause(start_time + 40ms);
    controller.pause(start_time + 50ms);
    controller.start();
    check(controller.run_state() == Controller::RunState::Paused, "重复暂停和启动应保留暂停状态");
    expect_idle(controller.tick(wow::TargetAbsent{}, start_time + 200ms));
    controller.resume(start_time + 240ms);
    check(controller.run_state() == Controller::RunState::Running, "恢复后应进入运行状态");
    expect_idle(controller.tick(target, start_time + 299ms));
    const auto timeout = controller.tick(target, start_time + 300ms);
    check(std::holds_alternative<wow::ConfirmationTimedOut>(timeout), "显式暂停应仅冻结暂停期间的计时");

    controller.stop();
    expect_idle(controller.tick(target, start_time + 310ms));
    controller.start();
    expect_click(controller.tick(target, start_time + 320ms), target);
    controller.stop();
    controller.start();
    expect_idle(controller.tick(wow::TargetAbsent{}, start_time + 321ms));
    expect_click(controller.tick(target, start_time + 322ms), target);
}

void test_invalid_timeout() {
    for (auto timeout : {0ms, -1ms}) {
        try {
            Controller controller(timeout);
        } catch (const std::invalid_argument&) {
            continue;
        }
        throw std::runtime_error("应拒绝非正数的确认时限");
    }
}

} // 匿名命名空间

int main() {
    try {
        test_confirmation();
        test_timeout();
        test_lifecycle();
        test_invalid_timeout();
        return 0;
    } catch (const std::exception& error) {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
}
