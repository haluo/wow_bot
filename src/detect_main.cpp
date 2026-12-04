#include "cli/scene_commands.hpp"
#include "runtime/frame_source.hpp"
#include "runtime/window_actions.hpp"

#include <cstdio>
#include <stdexcept>
#include <utility>

namespace {

void print_step(std::size_t index, const wow::SceneStep& step, const std::string& error) {
    std::printf("frame=%zu candidates=%zu", index, step.candidates.size());
    if (const auto* p = std::get_if<wow::Point>(&step.target)) std::printf(" selected=(%d,%d)", p->x, p->y);
    else if (std::holds_alternative<wow::TargetUncertain>(step.target)) std::printf(" uncertain");
    else if (std::holds_alternative<wow::FrameUnavailable>(step.target)) std::printf(" unavailable");
    else std::printf(" absent");
    if (step.decision.action) {
        const auto& action = *step.decision.action;
        if (const auto* tap = std::get_if<wow::KeyTap>(&action))
            std::printf(" key-tap-request=%s", wow::game_key_name(tap->key));
        else if (const auto* hold = std::get_if<wow::KeyHold>(&action))
            std::printf(" key-hold-request=%s duration-ms=%lld", wow::game_key_name(hold->key),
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

std::size_t run(wow::Scene& scene, wow::cli::Arguments& args) {
    wow::KeyBindings bindings;
    bool send = false;
    while (true) {
        if (args.consume(L"--send-input")) send = true;
        else if (args.consume(L"--bind")) {
            const auto action = wow::parse_game_key(args.take());
            bindings.bind(action, args.take());
        } else break;
    }
    if (!args.remaining()) throw std::invalid_argument("缺少 BMP 路径或窗口输入");
    wow::FrameSource source;
    if (args.consume(L"--window")) {
        if (args.remaining() != 2) throw std::invalid_argument("--window 需要完整窗口标题和采集帧数");
        const auto* title = args.take();
        const auto count = args.number();
        if (send) {
            wow::WindowActions executor(title, bindings, stopping);
            source = wow::window_sequence([&executor] { return executor.capture(); }, count);
            if (!SetConsoleCtrlHandler(interrupt, TRUE)) throw std::runtime_error("无法监听控制台中断");
            return wow::run_frames(scene, [&source]() -> std::optional<wow::TimedFrame> {
                if (stopping()) return std::nullopt;
                return source();
            }, print_step, executor);
        }
        source = wow::window_sequence(title, count);
    } else {
        if (send) throw std::invalid_argument("--send-input 只能搭配 --window，BMP 回放仅记录动作");
        std::vector<std::wstring> paths;
        while (args.remaining()) {
            if (args.peek().substr(0, 2) == L"--") throw std::invalid_argument("未知选项或选项位置有误，请查看 --help");
            paths.emplace_back(args.take());
        }
        source = wow::bmp_sequence(std::move(paths));
    }
    wow::ActionTimeline preview([&bindings](wow::GameKey key, bool down) {
        std::printf("preview key=%s vk=0x%02X %s\n", wow::game_key_name(key),
                    static_cast<unsigned>(bindings.resolve(key)), down ? "down" : "up");
    }, [](const wow::ClickRequest&) {});
    return wow::run_frames(scene, std::move(source), print_step, preview);
}

} // 匿名命名空间

int wmain(int argc, wchar_t** argv) {
    try {
        wow::cli::Arguments args(argc - 1, argv + 1);
        const auto create = wow::cli::select_scene(args);
        if (args.peek() == L"--help") {
            wow::cli::print_usage(stdout);
            return 0;
        }
        if (!create || !args.remaining()) {
            wow::cli::print_usage(stderr);
            return 2;
        }
        auto scene = create(args);
        return run(*scene, args) ? 0 : 1;
    } catch (const wow::cli::InvalidCommandSyntax&) {
        wow::cli::print_usage(stderr);
        return 2;
    } catch (const std::exception& error) {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
}
