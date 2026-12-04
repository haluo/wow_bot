#pragma once

#include "target_selector.hpp"
#include <opencv2/core.hpp>

namespace wow {

// 从标注框裁出灰度模板，查找当前帧中相似度最高的同尺寸区域。
class ReferenceDetector {
public:
    ReferenceDetector(const Frame& sample, Region box);
    std::vector<Detection> detect(const Frame& frame) const;
private:
    cv::Mat pattern_;
};

} // wow 命名空间
