#include "scenes/mining/command.hpp"
#include "scenes/mining/mining_scene.hpp"
#include "cli/detector_args.hpp"

#include <utility>

namespace wow::cli {
namespace {

std::unique_ptr<Scene> make_mining(Arguments& args) {
    auto ore = target_observer(args);
    MiningConfig config;
    while (true) {
        if (args.consume(L"--success-pixel")) config.completion_points.push_back(point_rule(args));
        else if (args.consume(L"--timeout-ms")) config.timeout = std::chrono::milliseconds(args.number());
        else break;
    }
    return std::make_unique<MiningScene>(std::move(ore), std::move(config));
}

} // 匿名命名空间

const SceneCommand mining_command{L"mining", "检测方式 [--success-pixel X Y R G B 容差] [--timeout-ms 毫秒] 输入", make_mining, true};

} // wow::cli 命名空间
