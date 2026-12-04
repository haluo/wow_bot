#include "cli/scene_commands.hpp"
#include "scenes/color_scene.hpp"
#include "scenes/detection_scene.hpp"
#include "scenes/mining/mining_scene.hpp"
#include "runtime/key_bindings.hpp"

#ifdef WOW_WITH_YOLO
#include "reference_detector.hpp"
#include "yolo_detector.hpp"
#endif

#include <cerrno>
#include <cwchar>
#include <stdexcept>
#include <utility>

namespace wow::cli {

bool Arguments::consume(std::wstring_view value) {
    if (!count_ || peek() != value) return false;
    take();
    return true;
}

const wchar_t* Arguments::take() {
    if (!count_) throw std::invalid_argument("参数不完整，请使用 --help 查看用法");
    --count_;
    return *values_++;
}

int Arguments::number() {
    const auto* s = take();
    wchar_t* end{};
    errno = 0;
    const long n = std::wcstol(s, &end, 10);
    if (s == end || *end || errno == ERANGE || n < 0)
        throw std::invalid_argument("参数应为非负整数");
    return static_cast<int>(n);
}

namespace {

std::uint8_t byte(Arguments& args) {
    const int value = args.number();
    if (value > 255) throw std::invalid_argument("颜色通道和容差须在 0 到 255 之间");
    return static_cast<std::uint8_t>(value);
}

PointRule point_rule(Arguments& args) {
    return {args.number(), args.number(), {byte(args), byte(args), byte(args)}, byte(args)};
}

TargetObserver target_observer(Arguments& args) {
    // 包含检测方式和至少一个输入，沿用旧命令的用法错误退出码。
    const auto mode = args.peek();
    if (mode == L"reference") {
        if (args.remaining() < 7) throw InvalidCommandSyntax{};
    } else if (mode == L"yolo") {
        if (args.remaining() < 5) throw InvalidCommandSyntax{};
    } else {
        throw InvalidCommandSyntax{};
    }
#ifdef WOW_WITH_YOLO
    static constexpr float min_confidence = 0.25f;
    if (args.consume(L"reference")) {
        const auto sample = load_bmp(args.take());
        const Region box{args.number(), args.number(), args.number(), args.number()};
        ReferenceDetector detector(sample, box);
        return TargetObserver([detector = std::move(detector)](const Frame& frame) {
            return detector.detect(frame);
        }, TargetSelector(0, min_confidence));
    }
    args.take();
    const auto* path = args.take();
    const int class_count = args.number();
    const int class_id = args.number();
    if (class_id >= class_count) throw std::invalid_argument("目标类别编号应小于类别总数");
    YoloDetector detector(path, class_count);
    return TargetObserver([detector = std::move(detector), class_id](const Frame& frame) mutable {
        return detector.detect(frame, class_id, min_confidence);
    }, TargetSelector(class_id, min_confidence));
#else
    throw std::invalid_argument("reference 和 yolo 需要启用 WOW_WITH_YOLO，当前构建可运行 colors");
#endif
}

std::unique_ptr<Scene> make_detection(Arguments& args) {
    return std::make_unique<DetectionScene>(target_observer(args));
}

std::unique_ptr<Scene> make_mining(Arguments& args) {
    auto ore = target_observer(args);
    MiningConfig config;
    while (true) {
        if (args.consume(L"--success-pixel")) config.completion_points.push_back(point_rule(args));
        else if (args.consume(L"--timeout-ms")) config.timeout = std::chrono::milliseconds(args.number());
        else break;
    }
    return std::make_unique<MiningScene>(std::move(ore), std::move(config));
}

std::unique_ptr<Scene> make_colors(Arguments& args) {
    std::vector<PointRule> points;
    while (args.consume(L"--point")) points.push_back(point_rule(args));
    std::optional<ActionRequest> action;
    if (args.consume(L"--tap")) action = KeyTap{parse_game_key(args.take())};
    else if (args.consume(L"--hold")) {
        const auto key = parse_game_key(args.take());
        action = KeyHold{key, std::chrono::milliseconds(args.number())};
    }
    return std::make_unique<ColorScene>(std::move(points), action);
}

struct SceneCommand {
    std::wstring_view name;
    SceneFactory create;
    const char* usage;
};

constexpr SceneCommand scenes[] = {
    {L"detection", make_detection, "  wow_detect [detection] 检测方式 输入\n"},
    {L"mining", make_mining, "  wow_detect mining 检测方式 [--success-pixel X Y R G B 容差] [--timeout-ms 毫秒] 输入\n"},
    {L"colors", make_colors, "  wow_detect colors --point X Y R G B 容差 [--point ...] [--tap 动作 | --hold 动作 毫秒] 输入\n"}
};

} // 匿名命名空间

SceneFactory select_scene(Arguments& args) {
    for (const auto& command : scenes)
        if (args.consume(command.name)) return command.create;
    // 兼容直接以检测器名称开头的旧命令。
    if (args.peek() == L"reference" || args.peek() == L"yolo") return make_detection;
    return nullptr;
}

void print_usage(std::FILE* out) {
    std::fputs("用法：\n", out);
    for (const auto& command : scenes) std::fputs(command.usage, out);
    std::fputs("检测方式（需启用 WOW_WITH_YOLO）：\n"
               "  reference 参考.bmp 左 上 宽 高\n"
               "  yolo 模型.onnx 类别总数 目标类别编号\n"
               "输入为一个或多个 BMP 路径，或 --window 完整窗口标题 帧数。\n"
               "输入前可添加 --bind 动作 单键（可重复），或用 --send-input 向前台目标窗口发送动作。默认仅记录。\n"
               "动作：Interact、Skill1、MoveForward、MoveBackward、TurnLeft、TurnRight、StrafeLeft、StrafeRight、Jump。\n"
               "按住时长为 1 到 2000 毫秒。\n", out);
}

} // wow::cli 命名空间
