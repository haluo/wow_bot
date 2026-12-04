#pragma once

#include "runtime/scene_runner.hpp"

namespace wow {

struct TimedFrame {
    std::optional<Frame> image;
    SceneTime time;
    std::string error;
};

// 返回空值表示输入结束。窗口采集失败是有时间戳的空帧，可以继续读取。
using FrameSource = std::function<std::optional<TimedFrame>()>;
using FrameTrace = std::function<void(std::size_t index, const SceneStep&, const std::string& error)>;

FrameSource bmp_sequence(std::vector<std::wstring> paths);
FrameSource window_sequence(std::wstring title, int count);
// 窗口执行器传入固定目标的采集函数，沿用相同的节拍和错误处理。
FrameSource window_sequence(std::function<Frame()> capture, int count);

// 顺序消费输入并记录每一步，返回成功读取的帧数。
std::size_t run_frames(Scene& scene, FrameSource next, const FrameTrace& trace,
                       SceneRunner::ActionSink on_action = {});
std::size_t run_frames(Scene& scene, FrameSource next, const FrameTrace& trace, ActionExecutor& executor);

} // wow 命名空间
