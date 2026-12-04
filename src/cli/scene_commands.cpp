#include "cli/scene_commands.hpp"
#include "runtime/frame_source.hpp"
#include "runtime/window_actions.hpp"

#include <cstdio>
#include <stdexcept>
#include <utility>

namespace wow::cli {
namespace {

void print_step(std::size_t index, const SceneStep& step, const std::string& error) {
    std::printf("frame=%zu candidates=%zu", index, step.candidates.size());
    if (const auto* p = std::get_if<Point>(&step.target)) std::printf(" selected=(%d,%d)", p->x, p->y);
    else if (std::holds_alternative<TargetUncertain>(step.target)) std::printf(" uncertain");
    else if (std::holds_alternative<FrameUnavailable>(step.target)) std::printf(" unavailable");
    else std::printf(" absent");
    if (step.guidance)
        std::printf(" distance-px=%.2f turn-deg=%.1f", step.guidance->distance_px, step.guidance->turn_degrees);
    if (step.decision.action) {
        const auto& action = *step.decision.action;
        if (const auto* tap = std::get_if<KeyTap>(&action))
            std::printf(" key-tap-request=%s", game_key_name(tap->key));
        else if (const auto* hold = std::get_if<KeyHold>(&action))
            std::printf(" key-hold-request=%s duration-ms=%lld", game_key_name(hold->key),
                        static_cast<long long>(hold->duration.count()));
        else std::printf(" click-request");
    }
    const auto event = step.decision.event;
    if (!event.empty()) std::printf(" %.*s", static_cast<int>(event.size()), event.data());
    if (!error.empty()) std::printf(" error=%s", error.c_str());
    std::printf("\n");
    for (const auto& candidate : step.candidates) {
        const auto& b = candidate.box;
        std::printf("  class=%d score=%.3f box=(%d,%d,%d,%d)\n",
                    candidate.class_id, candidate.confidence, b.x, b.y, b.width, b.height);
    }
}

volatile LONG interrupted = 0;

bool stopping() { return InterlockedCompareExchange(&interrupted, 0, 0) != 0; }

BOOL WINAPI interrupt(DWORD event) {
    if (event != CTRL_C_EVENT && event != CTRL_BREAK_EVENT) return FALSE;
    InterlockedExchange(&interrupted, 1);
    return TRUE;
}

std::size_t run(Scene& scene, Arguments& args) {
    KeyBindings bindings;
    bool send = false;
    while (true) {
        if (args.consume(L"--send-input")) send = true;
        else if (args.consume(L"--bind")) {
            const auto action = parse_game_key(args.take());
            bindings.bind(action, args.take());
        } else break;
    }
    if (!args.remaining()) throw std::invalid_argument("缺少 BMP 路径或窗口输入");
    FrameSource source;
    if (args.consume(L"--window")) {
        if (args.remaining() != 2) throw std::invalid_argument("--window 需要完整窗口标题和采集帧数");
        const auto* title = args.take();
        const auto count = args.number();
        if (send) {
            WindowActions executor(title, bindings, stopping);
            source = window_sequence([&executor] { return executor.capture(); }, count);
            if (!SetConsoleCtrlHandler(interrupt, TRUE)) throw std::runtime_error("无法监听控制台中断");
            return run_frames(scene, [&source]() -> std::optional<TimedFrame> {
                if (stopping()) return std::nullopt;
                return source();
            }, print_step, executor);
        }
        source = window_sequence(title, count);
    } else {
        if (send) throw std::invalid_argument("--send-input 只能搭配 --window，BMP 回放仅记录动作");
        std::vector<std::wstring> paths;
        while (args.remaining()) {
            if (args.peek().substr(0, 2) == L"--") throw std::invalid_argument("未知选项或选项位置有误，请查看 --help");
            paths.emplace_back(args.take());
        }
        source = bmp_sequence(std::move(paths));
    }
    ActionTimeline preview([&bindings](GameKey key, bool down) {
        std::printf("preview key=%s vk=0x%02X %s\n", game_key_name(key),
                    static_cast<unsigned>(bindings.resolve(key)), down ? "down" : "up");
    }, [](const ClickRequest&) {});
    return run_frames(scene, std::move(source), print_step, preview);
}

using Commands = std::initializer_list<const SceneCommand*>;

void print_usage(std::FILE* out, const char* program, Commands commands, const SceneCommand* legacy_detection) {
    std::fputs("用法：\n", out);
    bool uses_detector = false;
    for (const auto* command : commands) {
        std::fprintf(out, "  %s", program);
        if (commands.size() > 1)
            std::fprintf(out, command == legacy_detection ? " [%ls]" : " %ls", command->name);
        std::fprintf(out, " %s\n", command->arguments);
        uses_detector = uses_detector || command->uses_detector;
    }
    if (uses_detector)
        std::fputs("检测方式（需启用 WOW_WITH_YOLO）：\n"
                   "  reference 参考.bmp 左 上 宽 高\n"
                   "  yolo 模型.onnx 类别总数 目标类别编号\n", out);
    std::fputs("输入为一个或多个 BMP 路径，或 --window 完整窗口标题 帧数。\n"
               "输入前可添加 --bind 动作 单键（可重复），或用 --send-input 向前台目标窗口发送动作。默认仅记录。\n"
               "动作：Interact、Skill1、MoveForward、MoveBackward、TurnLeft、TurnRight、StrafeLeft、StrafeRight、Jump。\n"
               "按住时长为 1 到 2000 毫秒。\n", out);
}

} // 匿名命名空间

int run_cli(int argc, wchar_t** argv, const char* program, Commands commands,
            const SceneCommand* legacy_detection) {
    try {
        Arguments args(argc - 1, argv + 1);
        const SceneCommand* selected = nullptr;
        if (commands.size() == 1) {
            selected = *commands.begin();
        } else {
            for (const auto* command : commands) {
                if (args.consume(command->name)) {
                    selected = command;
                    break;
                }
            }
            if (!selected && (args.peek() == L"reference" || args.peek() == L"yolo"))
                selected = legacy_detection;
        }
        if (args.peek() == L"--help") {
            print_usage(stdout, program, commands, legacy_detection);
            return 0;
        }
        if (!selected || !args.remaining()) throw InvalidCommandSyntax{};
        auto scene = selected->create(args);
        return run(*scene, args) ? 0 : 1;
    } catch (const InvalidCommandSyntax&) {
        print_usage(stderr, program, commands, legacy_detection);
        return 2;
    } catch (const std::exception& error) {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
}

} // wow::cli 命名空间
