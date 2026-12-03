#include "cli/scene_commands.hpp"
#include "runtime/frame_source.hpp"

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
    if (step.decision.action) std::printf(" click-request");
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

wow::FrameSource input(wow::cli::Arguments& args) {
    if (!args.remaining()) throw std::invalid_argument("缺少 BMP 路径或窗口输入");
    if (args.consume(L"--window")) {
        if (args.remaining() != 2) throw std::invalid_argument("--window 需要完整窗口标题和采集帧数");
        const auto* title = args.take();
        return wow::window_sequence(title, args.number());
    }
    std::vector<std::wstring> paths;
    while (args.remaining()) paths.emplace_back(args.take());
    return wow::bmp_sequence(std::move(paths));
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
        return wow::run_frames(*scene, input(args), print_step) ? 0 : 1;
    } catch (const wow::cli::InvalidCommandSyntax&) {
        wow::cli::print_usage(stderr);
        return 2;
    } catch (const std::exception& error) {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
}
