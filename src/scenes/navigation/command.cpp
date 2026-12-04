#include "scenes/navigation/command.hpp"
#include <stdexcept>

namespace wow::cli {

NavigationConfig navigation_options(Arguments& args) {
    NavigationConfig config;
    auto& map = config.map;
    map.area = {args.number(), args.number(), args.number(), args.number()};
    bool player = false, tip = false, ore = false;
    while (true) {
        if (args.consume(L"--player")) {
            map.player = {args.number(), args.number()};
            player = true;
        } else if (args.consume(L"--tip")) {
            map.tip_inner = args.number();
            map.tip_outer = args.number();
            map.tip = {rgb(args), args.number()};
            tip = true;
        } else if (args.consume(L"--ore")) {
            map.ore = {rgb(args), args.number()};
            ore = true;
        } else if (args.consume(L"--arrive-px")) config.arrival_px = args.number();
        else if (args.consume(L"--aligned-deg")) config.aligned_degrees = args.number();
        else if (args.consume(L"--progress-px")) config.progress_px = args.number();
        else if (args.consume(L"--track-px")) config.track_px = args.number();
        else if (args.consume(L"--icon-span")) map.max_icon_span = args.number();
        else if (args.consume(L"--turn-ms")) config.turn = std::chrono::milliseconds(args.number());
        else if (args.consume(L"--forward-ms")) config.forward = std::chrono::milliseconds(args.number());
        else break;
    }
    if (!player || !tip || !ore) throw std::invalid_argument("小地图导航需要 --player、--tip 和 --ore 标定");
    return config;
}

namespace {
std::unique_ptr<Scene> make_navigation(Arguments& args) {
    if (!args.consume(L"--minimap")) throw InvalidCommandSyntax{};
    return std::make_unique<NavigationScene>(navigation_options(args));
}
} // 匿名命名空间

const SceneCommand navigation_command{
    L"navigation", "--minimap X Y 宽 高 --player X Y --tip 内半径 外半径 R G B 容差 --ore R G B 容差 "
                   "[--arrive-px 像素] [--aligned-deg 度] [--progress-px 像素] [--track-px 像素] "
                   "[--icon-span 像素] [--turn-ms 毫秒] [--forward-ms 毫秒] 输入", make_navigation};

} // wow::cli 命名空间
