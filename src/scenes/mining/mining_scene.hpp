#pragma once

#include "scenes/target_observer.hpp"
#include "match_points.hpp"

namespace wow {

struct MiningConfig {
    // 标定拾取等明确的采集完成提示，坐标相对于当前帧。空列表可用于观察交互请求。
    std::vector<PointRule> completion_points;
    SceneTime::duration timeout = std::chrono::seconds(8);
    std::optional<Region> excluded; // 转入主画面采矿后排除小地图。
};

class MiningScene final : public Scene {
public:
    MiningScene(TargetObserver ore, MiningConfig config = {});
    void reset() override;
    SceneStep tick(const Frame& frame, SceneTime now) override;

private:
    enum class Phase { Searching, AwaitingResult, WaitingForClear };
    std::optional<bool> observe_completion(const Frame& frame) const;
    SceneDecision decide(const Observation& ore, std::optional<bool> completion, SceneTime now);

    TargetObserver ore_;
    MiningConfig config_;
    Phase phase_ = Phase::Searching;
    SceneTime requested_at_{};
    bool ore_cleared_ = false;
};

} // wow 命名空间
