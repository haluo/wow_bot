#include "target_selector.hpp"

#include <cstdio>
#include <limits>
#include <stdexcept>

namespace {
void check(bool value, const char* message) {
    if (!value) throw std::runtime_error(message);
}
}

int main() {
    try {
        const wow::Frame frame(200, 100);
        wow::TargetSelector selector(1, 0.5f, 20);
        const wow::Detection left{1, {10, 10, 20, 20}, 0.8f};
        const wow::Detection right{1, {140, 20, 20, 20}, 0.8f};
        const wow::Detection moved{1, {15, 12, 20, 20}, 0.5f};
        const std::vector<wow::Detection> noise{
            {0, left.box, 1}, {1, left.box, 0.4f}, {1, {-1, 0, 5, 10}, 1},
            {1, left.box, std::numeric_limits<float>::quiet_NaN()}
        };
        check(std::holds_alternative<wow::TargetAbsent>(selector.observe(frame, noise)), "应过滤错误类别和无效框");
        auto point = std::get<wow::Point>(selector.observe(frame, {right, left}));
        check(point.x == 20 && point.y == 20, "同分时应稳定选择锚点");
        point = std::get<wow::Point>(selector.observe(frame, {right, moved}));
        check(point.x == 25 && point.y == 22, "应跟踪原目标，忽略远处更高分的候选");
        check(std::holds_alternative<wow::TargetUncertain>(selector.observe(frame, {right})), "一帧漏检应等待");
        check(std::get<wow::Point>(selector.observe(frame, {moved})).x == 25, "漏检后可找回原目标");

        wow::Controller controller(std::chrono::seconds(2));
        controller.start();
        auto now = wow::Controller::Clock::time_point{};
        auto tick = [&](const std::vector<wow::Detection>& boxes) {
            now += std::chrono::milliseconds(100);
            return controller.tick(selector.observe(frame, boxes), now);
        };
        check(std::holds_alternative<wow::ClickRequest>(tick({moved})), "首次选中应请求点击");
        check(std::holds_alternative<std::monostate>(tick({right})), "短暂漏检不能确认消失");
        check(std::holds_alternative<wow::TargetDisappeared>(tick({right})), "连续漏检应先报告旧目标消失");
        auto next = std::get<wow::ClickRequest>(tick({right}));
        check(next.position.x == 150 && next.position.y == 30, "下一帧才可选择其他目标");
        selector.reset();
        check(std::holds_alternative<wow::TargetAbsent>(selector.observe(frame, {})), "重置应清除历史目标");
        return 0;
    } catch (const std::exception& error) {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
}
