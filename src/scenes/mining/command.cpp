#include "scenes/mining/command.hpp"
#include "scenes/mining/mining_scene.hpp"
#include "cli/detector_args.hpp"
#include "scenes/navigation/command.hpp"

#include <utility>

namespace wow::cli {
namespace {

std::unique_ptr<Scene> make_mining(Arguments& args) {
    auto ore = target_observer(args);
    MiningConfig config;
    std::optional<NavigationConfig> navigation;
    while (true) {
        if (args.consume(L"--success-pixel")) config.completion_points.push_back(point_rule(args));
        else if (args.consume(L"--timeout-ms")) config.timeout = std::chrono::milliseconds(args.number());
        else if (args.consume(L"--minimap")) navigation = navigation_options(args);
        else break;
    }
    if (navigation) config.excluded = navigation->map.area;
    auto mining = std::make_unique<MiningScene>(std::move(ore), std::move(config));
    if (navigation) return std::make_unique<NavigationScene>(*navigation, std::move(mining));
    return mining;
}

} // 匿名命名空间

const SceneCommand mining_command{L"mining", "检测方式 [--success-pixel X Y R G B 容差] [--timeout-ms 毫秒] "
                                            "[--minimap X Y 宽 高 --player X Y --tip 内半径 外半径 R G B 容差 "
                                            "--ore R G B 容差] 输入", make_mining, true};

} // wow::cli 命名空间
