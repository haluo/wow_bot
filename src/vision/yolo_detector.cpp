#include "yolo_detector.hpp"
#include "yolo_output.hpp"

#include <opencv2/imgproc.hpp>
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <limits>
#include <stdexcept>

namespace wow {

YoloDetector::YoloDetector(const std::wstring& model_path, int class_count, int input_size)
    : class_count_(class_count), input_size_(input_size) {
    if (class_count <= 0 || class_count > std::numeric_limits<int>::max() - 5 || input_size <= 0)
        throw std::invalid_argument("模型类别数和输入尺寸无效");
    // 通过宽字符路径读入，支持中文模型文件名。
    std::ifstream file(std::filesystem::path(model_path), std::ios::binary | std::ios::ate);
    const auto size = file.tellg();
    if (size <= 0) throw std::runtime_error("无法打开 ONNX 模型或模型为空");
    std::vector<char> bytes(static_cast<std::size_t>(size));
    file.seekg(0);
    if (!file.read(bytes.data(), static_cast<std::streamsize>(bytes.size())))
        throw std::runtime_error("读取 ONNX 模型失败");
    net_ = cv::dnn::readNetFromONNX(bytes.data(), bytes.size());
}

std::vector<Detection> YoloDetector::detect(const Frame& frame, int class_id, float min_confidence) {
    if (class_id < 0 || class_id >= class_count_ || !std::isfinite(min_confidence) ||
        min_confidence <= 0 || min_confidence > 1)
        throw std::invalid_argument("目标类别或置信度阈值无效");

    const double scale = double(input_size_) / std::max(frame.width(), frame.height());
    const int w = std::max(1, int(std::round(frame.width() * scale)));
    const int h = std::max(1, int(std::round(frame.height() * scale)));
    const int left = (input_size_ - w) / 2, top = (input_size_ - h) / 2;
    cv::Mat bgra(frame.height(), frame.width(), CV_8UC4, const_cast<Pixel*>(frame.data()));
    cv::Mat bgr;
    cv::cvtColor(bgra, bgr, cv::COLOR_BGRA2BGR);
    cv::Mat padded(input_size_, input_size_, CV_8UC3, cv::Scalar::all(114));
    cv::Mat content = padded(cv::Rect(left, top, w, h));
    cv::resize(bgr, content, content.size());
    net_.setInput(cv::dnn::blobFromImage(padded, 1.0 / 255, padded.size(), {}, true));
    std::vector<cv::Mat> outputs;
    net_.forward(outputs, net_.getUnconnectedOutLayersNames());
    return detail::decode_yolo_output(outputs, {frame.width(), frame.height()}, {left, top, w, h},
                                      class_count_, class_id, min_confidence);
}

std::vector<Detection> detail::decode_yolo_output(const std::vector<cv::Mat>& outputs, cv::Size frame,
                                                 cv::Rect content, int class_count, int class_id, float min_confidence) {
    cv::Mat rows;
    bool has_objectness = false;
    for (const auto& output : outputs) {
        if (output.dims != 3 || output.size[0] != 1 || output.type() != CV_32F) continue;
        const bool v5 = output.size[2] == class_count + 5;
        const bool v8 = output.size[1] == class_count + 4;
        if (!v5 && !v8) continue;
        if (!rows.empty() || (v5 && v8))
            throw std::runtime_error("检测输出布局有歧义，请检查模型类别数和导出格式");
        auto matrix = output.reshape(1, output.size[1]);
        has_objectness = v5;
        if (v5) rows = matrix;
        else cv::transpose(matrix, rows);
    }
    if (rows.empty())
        throw std::runtime_error("需要 YOLOv5 [1,N,5+C] 或 YOLOv8 [1,4+C,N] 检测输出，请核对类别数");

    std::vector<cv::Rect> boxes;
    std::vector<float> scores;
    // 去除填边并映射回实际缩放后的像素尺寸，截断越出原始帧的部分。
    auto map_x = [&](double x) { return std::clamp((x - content.x) * frame.width / content.width, 0.0, double(frame.width)); };
    auto map_y = [&](double y) { return std::clamp((y - content.y) * frame.height / content.height, 0.0, double(frame.height)); };
    for (int i = 0; i < rows.rows; ++i) {
        const float* row = rows.ptr<float>(i);
        const float* classes = row + (has_objectness ? 5 : 4);
        const float score = classes[class_id] * (has_objectness ? row[4] : 1.0f);
        if (!std::isfinite(score) || score < min_confidence || score > 1 ||
            std::max_element(classes, classes + class_count) != classes + class_id)
            continue;
        if (!std::isfinite(row[0]) || !std::isfinite(row[1]) || !std::isfinite(row[2]) ||
            !std::isfinite(row[3]) || row[2] <= 0 || row[3] <= 0) continue;

        const int x = int(std::floor(map_x(row[0] - 0.5 * row[2])));
        const int y = int(std::floor(map_y(row[1] - 0.5 * row[3])));
        const int right = int(std::ceil(map_x(row[0] + 0.5 * row[2])));
        const int bottom = int(std::ceil(map_y(row[1] + 0.5 * row[3])));
        if (right > x && bottom > y) {
            boxes.emplace_back(x, y, right - x, bottom - y);
            scores.push_back(score);
        }
    }
    std::vector<int> keep;
    cv::dnn::NMSBoxes(boxes, scores, 0.0f, 0.45f, keep);
    std::vector<Detection> detections;
    for (int i : keep) {
        const auto& b = boxes[i];
        detections.push_back({class_id, {b.x, b.y, b.width, b.height}, scores[i]});
    }
    return detections;
}

} // wow 命名空间
