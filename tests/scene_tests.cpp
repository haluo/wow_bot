#include "runtime/frame_source.hpp"
#include "scenes/colors/color_scene.hpp"
#include "scenes/detection/detection_scene.hpp"
#include "scenes/mining/mining_scene.hpp"

#include <cstdio>
#include <stdexcept>

namespace {
using namespace std::chrono_literals;
using wow::SceneTime;

void check(bool value, const char* message) {
    if (!value) throw std::runtime_error(message);
}

// 左上角表示矿脉存在，右侧两个独立的像素共同组成完成提示。
wow::Frame make_frame(bool ore, bool success, int width = 5) {
    wow::Frame frame(width, 1);
    frame.data()[0].red = ore ? 255 : 0;
    if (width > 2) frame.data()[2].blue = success ? 128 : 0;
    if (width > 3) frame.data()[3].green = success ? 255 : 0;
    return frame;
}

wow::TargetObserver observer(int& calls) {
    return wow::TargetObserver([&calls](const wow::Frame& frame) {
        ++calls;
        std::vector<wow::Detection> found;
        if (frame.at(0, 0).red) found.push_back({0, {0, 0, 2, 1}, 1.0f});
        return found;
    }, wow::TargetSelector(0, 0.5f));
}

wow::MiningConfig mining_config() {
    return {{{2, 0, {0, 0, 128}}, {3, 0, {0, 255, 0}}}, 500ms};
}

void test_mining_evidence() {
    int detections = 0, actions = 0;
    wow::MiningScene mining(observer(detections), mining_config());
    wow::SceneRunner runner(mining, [&](const wow::ClickRequest& click) {
        check(click.position.x == 1 && click.position.y == 0, "请求须沿用本帧选中的坐标");
        check(click.button == wow::MouseButton::Right, "采矿应请求右键交互");
        ++actions;
    });
    auto ore = make_frame(true, false);
    auto no_ore = make_frame(false, false);
    auto success = make_frame(false, true);
    auto stale = make_frame(true, true);
    auto partial = make_frame(true, true);
    partial.data()[3].green = 0;
    auto now = SceneTime{};
    runner.start();
    check(!runner.tick(&stale, now)->decision.action, "上次完成提示仍可见时不应发起交互");
    check(runner.tick(&ore, now + 10ms)->decision.action.has_value(), "应请求采矿交互");
    check(runner.tick(&partial, now + 20ms)->decision.event == "awaiting-mining-result", "局部颜色不足以确认完成");
    check(std::holds_alternative<wow::FrameUnavailable>(runner.tick(nullptr, now + 30ms)->target),
          "采集失败应向记录器报告空帧");
    runner.tick(&no_ore, now + 40ms);
    auto cleared = runner.tick(&no_ore, now + 50ms);
    check(std::holds_alternative<wow::TargetAbsent>(cleared->target) &&
          cleared->decision.event == "awaiting-mining-result", "矿脉消失后仍应等待明确结果");
    check(runner.tick(&success, now + 60ms)->decision.event == "mining-complete", "独立完成信号应结束等待");
    check(!runner.tick(&stale, now + 70ms)->decision.action, "旧完成提示须消退");
    runner.tick(&ore, now + 80ms);
    check(actions == 2 && detections == 8, "每份有效帧只检测一次，每次交互只分发一次");
}

void test_lifecycle_and_geometry() {
    int detections = 0;
    wow::MiningScene mining(observer(detections), mining_config());
    wow::SceneRunner runner(mining);
    const auto now = SceneTime{};
    const auto ore = make_frame(true, false);
    check(!runner.tick(&ore, now), "停止期间应跳过检测");
    runner.start();
    runner.tick(&ore, now);
    runner.pause(now + 100ms);
    runner.pause(now + 200ms);
    runner.start();
    check(!runner.tick(&ore, now + 900ms) && detections == 1, "暂停期间应保留场景进度");
    runner.resume(now + 1000ms);
    check(runner.tick(&ore, now + 1399ms)->decision.event == "awaiting-mining-result", "显式暂停应冻结超时");
    check(runner.tick(&ore, now + 1400ms)->decision.event == "mining-timeout", "达到时限只报告超时");
    check(!runner.tick(&ore, now + 1410ms)->decision.action, "超时后不应反复点击同一矿脉");
    auto small = make_frame(true, false, 2);
    check(runner.tick(&small, now + 1420ms)->decision.event == "signal-out-of-frame", "改变尺寸须重置，越界标定须显式可见");
    check(runner.tick(&ore, now + 1430ms)->decision.action.has_value(), "几何尺寸恢复后应重新观察");
    runner.stop();
    runner.start();
    check(runner.tick(&ore, now + 1440ms)->decision.action.has_value(), "重新启动须清除待确认操作");
}

void test_legacy_replay() {
    int detections = 0;
    wow::DetectionScene legacy(observer(detections));
    auto source = [i = 0]() mutable -> std::optional<wow::TimedFrame> {
        if (i == 4) return std::nullopt;
        const auto time = SceneTime{} + 100ms * i++;
        if (i == 2) return wow::TimedFrame{std::nullopt, time, "模拟采集失败"};
        return wow::TimedFrame{make_frame(i == 1, false), time, {}};
    };
    int clicks = 0, records = 0;
    const auto valid = wow::run_frames(legacy, source, [&](std::size_t index, const wow::SceneStep& step, const std::string& error) {
        ++records;
        if (index == 2) check(!error.empty() && std::holds_alternative<wow::FrameUnavailable>(step.target), "缺帧应保留原因");
        if (index == 4) check(step.decision.event == "confirmed", "旧检测场景应保留消失确认语义");
    }, [&](const wow::ClickRequest&) { ++clicks; });
    check(valid == 3 && detections == 3 && clicks == 1 && records == 4, "记录器、动作回调或有效帧计数错误");
}

void test_color_observation() {
    wow::ColorScene colors({{2, 0, {0, 0, 127}, 1}, {3, 0, {0, 255, 0}}});
    auto frame = make_frame(false, true);
    auto matched = colors.tick(frame, SceneTime{});
    const auto* anchor = std::get_if<wow::Point>(&matched.target);
    check(matched.decision.event == "color-match" && anchor && anchor->x == 2 && anchor->y == 0,
          "全部点满足容差时应报告第一个标记坐标");
    check(!matched.decision.action && matched.candidates.empty(), "固定位置判色只产生观察结果");

    frame.data()[3].green = 0;
    const auto missed = colors.tick(frame, SceneTime{});
    check(std::holds_alternative<wow::TargetAbsent>(missed.target) && missed.decision.event == "color-mismatch",
          "任意点颜色不符应报告未命中");
    const auto outside = colors.tick(make_frame(false, false, 2), SceneTime{});
    check(std::holds_alternative<wow::TargetUncertain>(outside.target) && outside.decision.event == "color-out-of-frame",
          "尺寸变化导致的越界应与颜色不符区分");
}
} // 匿名命名空间

int main() {
    try {
        test_mining_evidence();
        test_lifecycle_and_geometry();
        test_legacy_replay();
        test_color_observation();
        return 0;
    } catch (const std::exception& error) {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
}
