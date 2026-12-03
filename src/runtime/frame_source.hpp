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

// 顺序消费输入并记录每一步，返回成功读取的帧数。
std::size_t run_frames(Scene& scene, FrameSource next, const FrameTrace& trace,
                       SceneRunner::ActionSink on_action = {});

} // wow 命名空间
