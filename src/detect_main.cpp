#include "yolo_detector.hpp"
#include "reference_detector.hpp"

#include <cerrno>
#include <cstdio>
#include <cwchar>
#include <string_view>
#include <stdexcept>

namespace {

int number(const wchar_t* s) {
    wchar_t* end{};
    errno = 0;
    const long n = std::wcstol(s, &end, 10);
    if (s == end || *end || errno == ERANGE || n < 0)
        throw std::invalid_argument("参数应为非负整数");
    return static_cast<int>(n);
}

constexpr float min_confidence = 0.25f;

template<class Detect>
void replay(int count, wchar_t** paths, int class_id, Detect detect) {
    wow::TargetSelector selector(class_id, min_confidence);
    wow::Controller controller(std::chrono::seconds(2));
    controller.start();
    cv::Size previous_size;
    for (int i = 0; i < count; ++i) {
        const auto frame = wow::load_bmp(paths[i]);
        const cv::Size size(frame.width(), frame.height());
        if (i > 0 && size != previous_size) {
            selector.reset();
            controller.stop();
            controller.start();
        }
        previous_size = size;
        const auto candidates = detect(frame);
        const auto observation = selector.observe(frame, candidates);
        // 离线回放每帧间隔 100 毫秒，推理耗时不影响回放的确认时限。
        const auto now = wow::Controller::Clock::time_point{} + std::chrono::milliseconds(100LL * i);
        const auto event = controller.tick(observation, now);
        std::printf("frame=%d candidates=%zu", i + 1, candidates.size());
        if (const auto* point = std::get_if<wow::Point>(&observation))
            std::printf(" selected=(%d,%d)", point->x, point->y);
        else if (std::holds_alternative<wow::TargetUncertain>(observation)) std::printf(" uncertain");
        else std::printf(" absent");
        if (std::holds_alternative<wow::ClickRequest>(event)) std::printf(" click-request");
        if (std::holds_alternative<wow::TargetDisappeared>(event)) std::printf(" confirmed");
        if (std::holds_alternative<wow::ConfirmationTimedOut>(event)) std::printf(" timeout");
        std::printf("\n");
        for (const auto& candidate : candidates) {
            const auto& b = candidate.box;
            std::printf("  class=%d score=%.3f box=(%d,%d,%d,%d)\n",
                        candidate.class_id, candidate.confidence, b.x, b.y, b.width, b.height);
        }
    }
}

} // 匿名命名空间

int wmain(int argc, wchar_t** argv) {
    try {
        const std::wstring_view mode = argc > 1 ? argv[1] : L"";
        if (mode == L"yolo" && argc >= 6) {
            const int class_id = number(argv[4]);
            wow::YoloDetector detector(argv[2], number(argv[3]));
            replay(argc - 5, argv + 5, class_id, [&](const wow::Frame& frame) {
                return detector.detect(frame, class_id, min_confidence);
            });
            return 0;
        }
        if (mode == L"reference" && argc >= 8) {
            const auto sample = wow::load_bmp(argv[2]);
            wow::ReferenceDetector detector(sample, {number(argv[3]), number(argv[4]), number(argv[5]), number(argv[6])});
            replay(argc - 7, argv + 7, 0, [&](const wow::Frame& frame) { return detector.detect(frame); });
            return 0;
        }
        std::fprintf(stderr, "用法：\n  wow_detect yolo 模型.onnx 类别总数 目标类别编号 第一帧.bmp [下一帧.bmp ...]\n"
                             "  wow_detect reference 参考.bmp 左 上 宽 高 第一帧.bmp [下一帧.bmp ...]\n");
        return mode == L"--help" ? 0 : 2;
    } catch (const std::exception& error) {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
}
