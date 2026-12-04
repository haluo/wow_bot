#include "reference_detector.hpp"

#include <opencv2/imgproc.hpp>
#include <algorithm>
#include <stdexcept>

namespace wow {
namespace {
cv::Mat grayscale(const Frame& frame) {
    cv::Mat gray;
    cv::Mat pixels(frame.height(), frame.width(), CV_8UC4, const_cast<Pixel*>(frame.data()));
    cv::cvtColor(pixels, gray, cv::COLOR_BGRA2GRAY);
    return gray;
}
} // 匿名命名空间

ReferenceDetector::ReferenceDetector(const Frame& sample, Region box) {
    if (box.width <= 0 || box.height <= 0 || box.x < 0 || box.y < 0 ||
        box.x > sample.width() - box.width || box.y > sample.height() - box.height)
        throw std::invalid_argument("参考框必须完整位于样本内");
    pattern_ = grayscale(sample)(cv::Rect(box.x, box.y, box.width, box.height)).clone();
    double low, high;
    cv::minMaxLoc(pattern_, &low, &high);
    if (low == high) throw std::invalid_argument("请选用有纹理的参考框");
}

std::vector<Detection> ReferenceDetector::detect(const Frame& frame) const {
    if (frame.width() < pattern_.cols || frame.height() < pattern_.rows) return {};
    cv::Mat scores;
    cv::matchTemplate(grayscale(frame), pattern_, scores, cv::TM_CCOEFF_NORMED);
    double score;
    cv::Point position;
    cv::minMaxLoc(scores, nullptr, &score, nullptr, &position);
    if (score < 0.85) return {};
    return {{0, {position.x, position.y, pattern_.cols, pattern_.rows}, float(std::min(score, 1.0))}};
}

} // wow 命名空间
