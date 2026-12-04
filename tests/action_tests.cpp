#include "runtime/frame_source.hpp"
#include "runtime/key_bindings.hpp"
#include "scenes/colors/color_scene.hpp"
#include <cstdio>
#include <stdexcept>

namespace {
using namespace wow;
using namespace std::chrono_literals;

void check(bool value, const char* message) {
    if (!value) throw std::runtime_error(message);
}

struct Output {
    std::vector<std::pair<GameKey, bool>> keys;
    ActionTimeline timeline{[this](GameKey key, bool down) { keys.emplace_back(key, down); },
                            [](const ClickRequest&) { throw std::runtime_error("意外的点击请求"); }};
    void check_pair(GameKey key) const {
        check(keys.size() == 2 && keys.front() == std::make_pair(key, true) &&
              keys.back() == std::make_pair(key, false), "应只按下一次并释放同一按键一次");
    }
};

void test_color_edge() {
    Output out;
    ColorScene scene({{0, 0, {0, 0, 0}}}, KeyTap{GameKey::Skill1});
    SceneRunner runner(scene, out.timeline);
    Frame frame(1, 1);
    runner.start();
    for (int i = 0; i < 10; ++i) runner.tick(&frame, SceneTime{} + 100ms * i);
    runner.tick(nullptr, SceneTime{} + 1s);
    runner.tick(&frame, SceneTime{} + 2s);
    out.check_pair(GameKey::Skill1);
    frame.data()[0].red = 255;
    runner.tick(&frame, SceneTime{} + 3s);
    frame.data()[0].red = 0;
    runner.tick(&frame, SceneTime{} + 4s);
    check(out.keys.size() == 4, "提示消失再出现时应再次触发");
}

void test_hold_lifecycle() {
    Output out;
    const auto start = SceneTime{};
    Frame frame(1, 1);
    ColorScene scene({{0, 0, {0, 0, 0}}}, KeyHold{GameKey::MoveForward, 300ms});
    SceneRunner runner(scene, out.timeline);
    runner.start();
    runner.tick(&frame, start);
    check(out.keys.size() == 1, "限时移动须立即按下");
    runner.pause(start + 100ms);
    out.check_pair(GameKey::MoveForward);
    runner.resume(start + 500ms);
    runner.tick(&frame, start + 1s);
    runner.stop();
    out.check_pair(GameKey::MoveForward);

    out.keys.clear();
    runner.start();
    runner.tick(&frame, start);
    runner.tick(nullptr, start + 20ms);
    out.check_pair(GameKey::MoveForward);
    runner.stop();
    out.keys.clear();
    runner.start();
    runner.tick(&frame, start);
    runner.stop();
    out.check_pair(GameKey::MoveForward);
}

void test_deadline_and_switch() {
    Output out;
    const auto start = SceneTime{};
    const auto move = KeyHold{GameKey::MoveForward, 300ms};
    out.timeline.submit(move, start);
    out.timeline.submit(move, start + 100ms);
    out.timeline.advance(start + 299ms);
    check(out.keys.size() == 1, "重复移动请求不应推迟时限");
    out.timeline.advance(start + 300ms);
    out.timeline.cancel();
    out.check_pair(GameKey::MoveForward);
    out.keys.clear();
    out.timeline.submit(move, start + 1s);
    out.timeline.submit(KeyTap{GameKey::Interact}, start + 1100ms);
    check(out.keys.size() == 4 && out.keys[1] == std::make_pair(GameKey::MoveForward, false) &&
          out.keys[2] == std::make_pair(GameKey::Interact, true), "更换动作前须先松开移动键");
}

void test_exception_cleanup() {
    Output out;
    ColorScene scene({{0, 0, {0, 0, 0}}}, KeyHold{GameKey::MoveForward, 500ms});
    try {
        run_frames(scene, [] { return TimedFrame{Frame(1, 1), SceneTime{}, {}}; },
                   [](std::size_t, const SceneStep&, const std::string&) { throw std::runtime_error("中断回放"); },
                   out.timeline);
    } catch (const std::runtime_error&) {}
    out.check_pair(GameKey::MoveForward);
}

void test_bindings_and_bounds() {
    KeyBindings bindings;
    check(bindings.resolve(parse_game_key(L"MoveForward")) == 'W', "前进键默认绑定错误");
    bindings.bind(GameKey::MoveForward, L"F12");
    check(bindings.resolve(GameKey::MoveForward) == 0x7b, "功能键重绑定失败");
    bool rejected = false;
    try { bindings.bind(GameKey::MoveForward, L"Ctrl+W"); }
    catch (const std::invalid_argument&) { rejected = true; }
    check(rejected && bindings.resolve(GameKey::MoveForward) == 0x7b, "非法绑定不应覆盖原值");
    for (const auto duration : {0ms, max_key_hold + 1ms}) {
        rejected = false;
        try { validate_hold(duration); }
        catch (const std::invalid_argument&) { rejected = true; }
        check(rejected, "应拒绝超出范围的按住时长");
    }
}
} // 匿名命名空间

int main() {
    try {
        test_color_edge();
        test_hold_lifecycle();
        test_deadline_and_switch();
        test_exception_cleanup();
        test_bindings_and_bounds();
        return 0;
    } catch (const std::exception& error) {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
}
