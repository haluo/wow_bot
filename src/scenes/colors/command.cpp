#include "scenes/colors/command.hpp"
#include "scenes/colors/color_scene.hpp"
#include "runtime/key_bindings.hpp"

#include <utility>

namespace wow::cli {
namespace {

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

} // 匿名命名空间

const SceneCommand colors_command{L"colors", "--point X Y R G B 容差 [--point ...] [--tap 动作 | --hold 动作 毫秒] 输入", make_colors};

} // wow::cli 命名空间
