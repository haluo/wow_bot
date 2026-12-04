#pragma once

#include "navigation/minimap.hpp"
#include "runtime/scene_runner.hpp"
#include <memory>

namespace wow {

struct NavigationConfig {
    MinimapConfig map;
    int arrival_px = 8, aligned_degrees = 12, progress_px = 2, track_px = 12;
    std::chrono::milliseconds turn{120}, forward{250};
};

class NavigationScene final : public Scene {
public:
    explicit NavigationScene(NavigationConfig config, std::unique_ptr<Scene> on_arrival = {});
    void reset() override;
    void interrupt() override;
    SceneStep tick(const Frame& frame, SceneTime now) override;
private:
    struct Pulse {
        GameKey key;
        Guidance before;
        Direction heading;
        SceneTime release;
        bool released = false;
        std::optional<bool> first_check;
    };
    Observation track(const std::vector<Point>& markers) const;
    SceneDecision approach(Guidance current, Direction heading, SceneTime now);
    SceneDecision verify(Guidance current, Direction heading);
    int& failures(GameKey key);

    NavigationConfig config_;
    MinimapObserver observer_;
    std::unique_ptr<Scene> on_arrival_;
    std::optional<Point> target_;
    std::optional<GameKey> intent_;
    std::optional<Pulse> pulse_;
    int near_frames_ = 0, failed_turns_ = 0, failed_moves_ = 0;
    bool arrived_ = false;
};

} // wow 命名空间
