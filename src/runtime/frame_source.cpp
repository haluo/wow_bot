#include "runtime/frame_source.hpp"
#include "capture.hpp"

#include <windows.h>
#include <stdexcept>
#include <utility>

namespace wow {
namespace {
constexpr auto interval = std::chrono::milliseconds(100);
}

FrameSource bmp_sequence(std::vector<std::wstring> paths) {
    return [paths = std::move(paths), i = std::size_t{0}]() mutable -> std::optional<TimedFrame> {
        if (i == paths.size()) return std::nullopt;
        const auto now = SceneTime{} + interval * static_cast<std::int64_t>(i);
        auto frame = load_bmp(paths[i]);
        ++i;
        return TimedFrame{std::move(frame), now, {}};
    };
}

FrameSource window_sequence(std::wstring title, int count) {
    if (title.empty() || count <= 0) throw std::invalid_argument("窗口标题不能为空，采集帧数须为正数");
    return window_sequence([title = std::move(title)] { return capture_client(title); }, count);
}

FrameSource window_sequence(std::function<Frame()> capture, int count) {
    if (count <= 0) throw std::invalid_argument("采集帧数须为正数");
    return [capture = std::move(capture), count, next = SceneTime::min()]() mutable -> std::optional<TimedFrame> {
        if (count == 0) return std::nullopt;
        --count;
        const auto before = std::chrono::steady_clock::now();
        if (next > before)
            Sleep(static_cast<DWORD>(std::chrono::ceil<std::chrono::milliseconds>(next - before).count()));
        const auto now = std::chrono::steady_clock::now();
        next = now + interval;
        try {
            return TimedFrame{capture(), now, {}};
        } catch (const std::runtime_error& error) {
            return TimedFrame{std::nullopt, now, error.what()};
        } catch (const std::out_of_range& error) {
            return TimedFrame{std::nullopt, now, error.what()};
        }
    };
}

static std::size_t run(SceneRunner& runner, FrameSource& next, const FrameTrace& trace) {
    runner.start();
    std::size_t valid = 0, index = 0;
    while (auto sample = next()) {
        const Frame* frame = sample->image ? &*sample->image : nullptr;
        const auto step = runner.tick(frame, sample->time);
        if (frame) ++valid;
        trace(++index, *step, sample->error);
    }
    runner.stop();
    return valid;
}

std::size_t run_frames(Scene& scene, FrameSource next, const FrameTrace& trace, SceneRunner::ActionSink on_action) {
    SceneRunner runner(scene, std::move(on_action));
    return run(runner, next, trace);
}

std::size_t run_frames(Scene& scene, FrameSource next, const FrameTrace& trace, ActionExecutor& executor) {
    SceneRunner runner(scene, executor);
    return run(runner, next, trace);
}

} // wow 命名空间
