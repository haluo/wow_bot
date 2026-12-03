#pragma once

#include "target_selector.hpp"
#include <opencv2/core.hpp>

namespace wow::detail {

// content 是模型输入中除去填边后的图像矩形，输出框使用原始帧坐标。
std::vector<Detection> decode_yolo_output(const std::vector<cv::Mat>& outputs, cv::Size frame,
                                         cv::Rect content, int class_count, int class_id, float min_confidence);

} // wow::detail 命名空间
