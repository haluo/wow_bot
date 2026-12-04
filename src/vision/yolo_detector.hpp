#pragma once

#include "target_selector.hpp"
#include <opencv2/dnn.hpp>

namespace wow {

class YoloDetector {
public:
    // 接受固定正方形输入的 ONNX 检测模型。类别数与导出模型保持一致。
    YoloDetector(const std::wstring& model_path, int class_count, int input_size = 640);
    std::vector<Detection> detect(const Frame& frame, int class_id, float min_confidence);

private:
    cv::dnn::Net net_;
    int class_count_;
    int input_size_;
};

} // wow 命名空间
