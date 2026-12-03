#pragma once

#include "runtime/scene_runner.hpp"
#include "target_selector.hpp"
#include <stdexcept>
#include <utility>

namespace wow {

using Detector = std::function<std::vector<Detection>(const Frame&)>;

// 同一有效帧只执行一次检测，供需要目标位置的场景组合使用。
class TargetObserver {
public:
    TargetObserver(Detector detect, TargetSelector selector)
        : detect_(std::move(detect)), selector_(std::move(selector)) {
        if (!detect_) throw std::invalid_argument("目标观察器需要检测函数");
    }
    SceneStep observe(const Frame& frame) {
        SceneStep step;
        step.candidates = detect_(frame);
        step.target = selector_.observe(frame, step.candidates);
        return step;
    }
    void reset() { selector_.reset(); }
private:
    Detector detect_;
    TargetSelector selector_;
};

} // wow 命名空间
