#pragma once

#include "cli/scene_commands.hpp"
#include "scenes/navigation/navigation_scene.hpp"

namespace wow::cli {
extern const SceneCommand navigation_command;
// 调用者已消费 --minimap，余下部分从小地图矩形开始。
NavigationConfig navigation_options(Arguments& args);
} // wow::cli 命名空间
