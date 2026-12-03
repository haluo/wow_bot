#pragma once

#include "controller.hpp"

namespace wow {

struct Detection {
    int class_id;
    Region box; // 当前帧的像素矩形。
    float confidence;
};

class TargetSelector {
public:
    TargetSelector(int class_id, float min_confidence, int tracking_radius = 80);

    // 每份有效帧调用一次。短暂漏检保留目标，连续两帧找不到才报告消失。
    Observation observe(const Frame& frame, const std::vector<Detection>& detections);
    // 切换窗口、采集区域或重新开始任务时，清除上一目标。
    void reset();

private:
    int class_id_;
    float min_confidence_;
    int tracking_radius_;
    std::optional<Point> previous_;
    bool missed_once_ = false;
};

} // wow 命名空间
