#pragma once

#include "match_points.hpp"
#include "runtime/scene_runner.hpp"

namespace wow {

// 观察固定位置的颜色标记，命中时报告第一个采样点的帧坐标。
class ColorScene final : public Scene {
public:
    explicit ColorScene(std::vector<PointRule> points);
    void reset() override {}
    SceneStep tick(const Frame& frame, SceneTime now) override;
private:
    std::vector<PointRule> points_;
};

} // wow 命名空间
