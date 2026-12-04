#include "scenes/detection/command.hpp"
#include "scenes/detection/detection_scene.hpp"
#include "cli/detector_args.hpp"

namespace wow::cli {
namespace {

std::unique_ptr<Scene> make_detection(Arguments& args) {
    return std::make_unique<DetectionScene>(target_observer(args));
}

} // 匿名命名空间

const SceneCommand detection_command{L"detection", "检测方式 输入", make_detection, true};

} // wow::cli 命名空间
