#pragma once

#include "frame.hpp"
#include <chrono>
#include <variant>

namespace wow {

enum class RunState { Stopped, Running, Paused };

struct Detection {
    int class_id;
    Region box; // 当前帧的像素矩形。
    float confidence;
};

struct FrameUnavailable {};
struct TargetAbsent {};
struct TargetUncertain {}; // 有画面，但暂时无法确认上一帧的目标是否已经消失。
// Point 表示已找到目标，坐标相对于本次识别的帧。
using Observation = std::variant<FrameUnavailable, TargetAbsent, Point, TargetUncertain>;

enum class MouseButton { Left, Right };
struct ClickRequest {
    Point position;
    MouseButton button = MouseButton::Left;
};

enum class GameKey { Interact, Skill1, MoveForward, MoveBackward, TurnLeft, TurnRight, StrafeLeft, StrafeRight, Jump };
struct KeyTap { GameKey key; };
struct KeyHold { GameKey key; std::chrono::milliseconds duration; };
using ActionRequest = std::variant<ClickRequest, KeyTap, KeyHold>;

} // wow 命名空间
