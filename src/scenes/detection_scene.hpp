#pragma once

#include "scenes/target_observer.hpp"
#include "controller.hpp"

namespace wow {

// 旧检测命令的交互策略，观察目标消失后输出 confirmed。
class DetectionScene final : public Scene {
public:
    explicit DetectionScene(TargetObserver observer);
    void reset() override;
    SceneStep tick(const Frame& frame, SceneTime now) override;
private:
    TargetObserver observer_;
    Controller controller_{std::chrono::seconds(2)};
};

} // wow 命名空间
