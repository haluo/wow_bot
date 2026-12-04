#pragma once

#include "match_points.hpp"
#include "runtime/scene_runner.hpp"

namespace wow {

// 观察固定位置的颜色标记，命中时报告第一个采样点的帧坐标。
class ColorScene final : public Scene {
public:
    explicit ColorScene(std::vector<PointRule> points, std::optional<ActionRequest> on_match = {});
    void reset() override { matched_ = false; }
    SceneStep tick(const Frame& frame, SceneTime now) override;
private:
    std::vector<PointRule> points_;
    std::optional<ActionRequest> on_match_;
    bool matched_ = false;
};

} // wow 命名空间
