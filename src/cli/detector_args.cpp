#include "cli/detector_args.hpp"
#include "cli/scene_commands.hpp"

#ifdef WOW_WITH_YOLO
#include "vision/reference_detector.hpp"
#include "vision/yolo_detector.hpp"
#endif

#include <stdexcept>
#include <utility>

namespace wow::cli {

TargetObserver target_observer(Arguments& args) {
    // 包含检测方式和至少一个输入，沿用旧命令的用法错误退出码。
    const auto mode = args.peek();
    if (mode == L"reference") {
        if (args.remaining() < 7) throw InvalidCommandSyntax{};
    } else if (mode == L"yolo") {
        if (args.remaining() < 5) throw InvalidCommandSyntax{};
    } else {
        throw InvalidCommandSyntax{};
    }
#ifdef WOW_WITH_YOLO
    static constexpr float min_confidence = 0.25f;
    if (args.consume(L"reference")) {
        const auto sample = load_bmp(args.take());
        const Region box{args.number(), args.number(), args.number(), args.number()};
        ReferenceDetector detector(sample, box);
        return TargetObserver([detector = std::move(detector)](const Frame& frame) {
            return detector.detect(frame);
        }, TargetSelector(0, min_confidence));
    }
    args.take();
    const auto* path = args.take();
    const int class_count = args.number();
    const int class_id = args.number();
    if (class_id >= class_count) throw std::invalid_argument("目标类别编号应小于类别总数");
    YoloDetector detector(path, class_count);
    return TargetObserver([detector = std::move(detector), class_id](const Frame& frame) mutable {
        return detector.detect(frame, class_id, min_confidence);
    }, TargetSelector(class_id, min_confidence));
#else
    throw std::invalid_argument("reference 和 yolo 需要启用 WOW_WITH_YOLO，当前构建可运行 colors");
#endif
}

} // wow::cli 命名空间
