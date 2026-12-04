#include "vision/reference_detector.hpp"
#include "vision/yolo_output.hpp"

#include <cmath>
#include <cstdio>
#include <stdexcept>

namespace {

void check(bool value, const char* message) {
    if (!value) throw std::runtime_error(message);
}

void test_yolo_output() {
    // 相似框、其他类别、落在填边内的框以及低目标置信度的框。
    float values[][7] = {
        {32,32,16,16,0.8f,0.75f,0.1f}, {32,32,16,16,0.7f,0.7f,0.1f},
        {5,30,10,10,1,0.3f,0.9f}, {32,5,16,8,1,0.9f,0.1f}, {16,20,4,4,0.1f,1,0}
    };
    const int dims[]{1,5,7};
    cv::Mat v5(3, dims, CV_32F, values);
    auto decode = [](const cv::Mat& output) {
        return wow::detail::decode_yolo_output({output}, {100,50}, {0,16,64,32}, 2, 0, 0.25f);
    };
    auto check_box = [](const std::vector<wow::Detection>& result, float score) {
        check(result.size() == 1, "应过滤其他类别、低分、填边和重复框");
        const auto& d = result.front();
        check(d.box.x == 37 && d.box.y == 12 && d.box.width == 26 && d.box.height == 26 &&
              std::abs(d.confidence - score) < 0.0001f, "原帧坐标或置信度错误");
    };
    check_box(decode(v5), 0.6f);
    const int v8_dims[]{1,6,2};
    float channels[]{32,32, 32,32, 16,16, 16,16, 0.75f,0.7f, 0.1f,0.1f};
    check_box(decode(cv::Mat(3, v8_dims, CV_32F, channels)), 0.75f);
    const int invalid_dims[]{1,10,10};
    try { decode(cv::Mat::zeros(3, invalid_dims, CV_32F)); }
    catch (const std::runtime_error&) { return; }
    throw std::runtime_error("应拒绝不支持的模型输出");
}

void test_thorium_sample() {
    const auto sample = wow::load_bmp(L"samples/thorium/small-thorium.bmp");
    const wow::Region box{101, 36, 150, 239};
    wow::ReferenceDetector detector(sample, box);
    wow::Frame scene(300, 280);
    check(detector.detect(scene).empty(), "空白画面应无命中");
    for (int y = 0; y < box.height; ++y) {
        for (int x = 0; x < box.width; ++x)
            scene.data()[(y + 12) * scene.width() + 33 + x] = sample.at(box.x + x, box.y + y);
    }
    auto found = detector.detect(scene);
    check(found.size() == 1 && found[0].box.x == 33 && found[0].box.y == 12 &&
          found[0].confidence > 0.99f, "参考图移动到新位置后应能定位");
}

} // 匿名命名空间

int main() {
    try {
        test_yolo_output();
        test_thorium_sample();
        return 0;
    } catch (const std::exception& error) {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
}
