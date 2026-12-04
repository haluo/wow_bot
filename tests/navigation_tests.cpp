#include "scenes/navigation/navigation_scene.hpp"
#include "scenes/mining/mining_scene.hpp"

#include <cstdio>
#include <stdexcept>

namespace {
using namespace wow;
using namespace std::chrono_literals;

void check(bool value, const char* reason) {
    if (!value) throw std::runtime_error(reason);
}

NavigationConfig config() {
    NavigationConfig c;
    c.map = {{0, 0, 48, 48}, {24, 24}, 3, 5, {{0, 220, 255}, 0}, {{255, 194, 30}, 0}, 5};
    return c;
}

constexpr Pixel tip{255, 220, 0, 0}, ore{30, 194, 255, 0};
constexpr Point north{24, 20}, east{28, 24}, south{24, 28};

void paint(Frame& frame, Point at, Pixel color) {
    frame.data()[at.y * frame.width() + at.x] = color;
}

Frame sample(Point arrow, std::initializer_list<Point> markers) {
    Frame frame(64, 48);
    paint(frame, arrow, tip);
    for (Point p : markers) {
        for (int y = p.y - 1; y <= p.y + 1; ++y)
            for (int x = p.x - 1; x <= p.x + 1; ++x) paint(frame, {x, y}, ore);
    }
    return frame;
}

void test_geometry_and_reading() {
    check(guidance({6, 6}, {0, -1}, {9, 6}).turn_degrees == 90, "北向东须右转");
    check(guidance({6, 6}, {0, -1}, {3, 6}).turn_degrees == -90, "北向西须左转");
    check(guidance({6, 6}, {0, -1}, {6, 9}).turn_degrees == 180, "正后方应稳定选同一方向");
    check(guidance({2, 5}, {1, 0}, {5, 9}).distance_px == 5, "距离计算错误");
    check(guidance({2, 5}, {1, 0}, {2, 5}).turn_degrees == 0, "重合时应无需转向");
    auto map = config().map;
    map.area = {5, 4, 43, 40};
    MinimapObserver observer(map);
    auto frame = sample(north, {{41, 24}, {47, 30}, {2, 2}});
    paint(frame, {10, 10}, ore);
    for (int x = 10; x <= 20; ++x) paint(frame, {x, 15}, ore);
    auto seen = observer.observe(frame);
    check(seen.in_frame && seen.heading && seen.heading->y == -1, "应读到偏移区域内的箭尖");
    check(seen.markers.size() == 1 && seen.markers[0].x == 41 && seen.markers[0].y == 24,
          "中心应使用整帧坐标，并排除边界图标、孤点和大色块");
    paint(frame, south, tip);
    check(!observer.observe(frame).heading, "方向色分布在两端时不可判断朝向");
    check(!observer.observe(Frame(47, 48)).in_frame, "区域被裁剪后应拒绝整次观测");
    map.player = {6, 6};
    try { MinimapObserver invalid(map); }
    catch (const std::invalid_argument&) { return; }
    throw std::runtime_error("不完整的箭尖采样环应在配置时报错");
}

// 每次调用代表新的采集帧。即使画面内容不变，回放时钟仍按 100 毫秒前进。
struct Replay {
    NavigationScene scene;
    std::vector<std::pair<GameKey, bool>> keys;
    ActionTimeline actions;
    SceneRunner runner;
    SceneTime now{};

    explicit Replay(std::unique_ptr<Scene> after = {})
        : scene(config(), std::move(after)),
          actions([this](GameKey k, bool down) { keys.emplace_back(k, down); }, [](const ClickRequest&) {}),
          runner(scene, actions) { runner.start(); }

    SceneStep tick(const Frame* frame) {
        now += 100ms;
        return *runner.tick(frame, now);
    }
    std::string_view event(const Frame& frame) { return tick(&frame).decision.event; }
};

void test_approach_and_handoff() {
    int world_checks = 0;
    TargetObserver detector([&](const Frame&) {
        ++world_checks;
        std::vector<Detection> found{{0, {30, 22, 4, 4}, 1.0f}};
        if (world_checks >= 2) found.push_back({0, {52, 18, 4, 4}, 0.9f});
        return found;
    }, TargetSelector(0, 0.5f));
    MiningConfig mining;
    mining.excluded = config().map.area;
    Replay run(std::make_unique<MiningScene>(std::move(detector), mining));
    auto turn = sample(north, {{41, 24}});
    auto aligned = sample(east, {{41, 24}});
    auto closer = sample(east, {{36, 24}});
    auto near = sample(east, {{31, 24}});
    check(run.event(turn) == "nav-acquiring" && run.event(turn) == "nav-turn", "右侧矿点需要右转");
    check(run.event(aligned) == "nav-release", "提前对准须立即松开转向键");
    check(run.event(aligned) == "nav-checking" && run.event(aligned) == "nav-turn-confirmed", "需要两帧确认转向");
    check(run.event(aligned) == "nav-acquiring" && run.event(aligned) == "nav-forward", "对准后须前进");
    check(run.event(aligned) == "nav-holding" && run.event(closer) == "nav-holding", "前进脉冲应有时限");
    check(run.event(closer) == "nav-release" && run.event(closer) == "nav-checking" &&
          run.event(closer) == "nav-move-confirmed", "松键后要验证实际距离缩短");
    run.event(closer);
    run.event(closer);
    check(run.event(near) == "nav-check-arrival" && run.event(near) == "nav-arrived" && world_checks == 0,
          "靠近先松键，连续两帧到达才可交接");
    using KeyEvent = std::pair<GameKey, bool>;
    check(run.keys == std::vector<KeyEvent>{{GameKey::TurnRight, true}, {GameKey::TurnRight, false},
              {GameKey::MoveForward, true}, {GameKey::MoveForward, false},
              {GameKey::MoveForward, true}, {GameKey::MoveForward, false}}, "按键顺序或松键错误");
    check(!run.tick(&near).decision.action, "不能点击小地图上的图标");
    const auto step = run.tick(&near);
    check(step.decision.action && step.decision.event == "mining-interact", "应把可见的世界矿脉交给采矿");
    const auto& click = std::get<ClickRequest>(*step.decision.action);
    check(click.position.x == 54 && click.position.y == 20 && click.button == MouseButton::Right, "交互坐标错误");
}

void test_interruptions() {
    auto left = sample(north, {{9, 24}});
    auto missing = sample(north, {});
    auto ambiguous = sample(north, {{9, 24}, {39, 24}});
    auto two_close = sample(north, {{9, 24}, {14, 24}});
    auto bad_heading = sample({1, 1}, {{9, 24}});
    Replay run;
    check(run.event(ambiguous) == "nav-target-ambiguous", "等距矿点不应猜选");
    run.event(left);
    run.event(left);
    check(run.keys.back() == std::make_pair(GameKey::TurnLeft, true), "负角应按左转键");
    check(run.event(missing) == "nav-target-lost" && !run.keys.back().second, "失去矿点须立即松键");
    check(run.event(sample(north, {{39, 24}})) == "nav-target-lost", "不能直接改追远处的其他矿点");
    check(run.event(two_close) == "nav-target-ambiguous", "近邻可能交换身份时应等待");
    check(run.event(bad_heading) == "nav-heading-unknown", "只有目标没有朝向应等待");
    run.event(left);
    run.tick(nullptr);
    check(run.event(left) == "nav-acquiring", "缺帧应中断连续观测");
    run.event(left);
    run.runner.pause(run.now);
    check(!run.keys.back().second, "暂停应立即松键");
    run.runner.resume(run.now + 50ms);
    check(run.event(left) == "nav-acquiring", "恢复后须重新确认");
}

void test_stalled(const Frame& before, const Frame& after, GameKey expected) {
    Replay run;
    for (int attempt = 0; attempt < 3; ++attempt) {
        check(run.event(before) == "nav-acquiring", "开始尝试前须重新观察");
        run.event(before);
        check(run.keys.back() == std::make_pair(expected, true), "重试动作错误");
        // 跳过按住期间，下一帧先松键，之后才可使用观测。
        run.now += 300ms;
        check(run.event(after) == "nav-release" && run.event(after) == "nav-checking", "须在松键后验证进展");
        check(run.event(after) == (attempt == 2 ? "nav-stalled" : "nav-no-progress"), "无有效进展应限制尝试次数");
    }
    check(run.event(before) == "nav-stalled" && run.keys.size() == 6, "卡住后不得自行重新按键");
    run.runner.stop();
    run.runner.start();
    check(run.event(before) == "nav-acquiring", "重新启动应解除停机状态");
}
} // 匿名命名空间

int main() {
    try {
        test_geometry_and_reading();
        test_approach_and_handoff();
        test_interruptions();
        test_stalled(sample(east, {{41, 24}}), sample(east, {{40, 24}}), GameKey::MoveForward);
        test_stalled(sample(north, {{41, 24}}), sample(north, {{40, 18}}), GameKey::TurnRight);
        return 0;
    } catch (const std::exception& e) {
        std::fprintf(stderr, "%s\n", e.what());
        return 1;
    }
}
