#pragma once

#include "runtime/scene_runner.hpp"
#include "match_points.hpp"
#include <initializer_list>
#include <memory>

namespace wow::cli {

struct InvalidCommandSyntax {};

// 场景组装函数消费自己的选项，余下参数由入口统一解释为帧源。
class Arguments {
public:
    Arguments(int count, wchar_t** values) : count_(count), values_(values) {}
    int remaining() const { return count_; }
    std::wstring_view peek() const { return count_ ? *values_ : L""; }
    bool consume(std::wstring_view value);
    const wchar_t* take();
    int number();
private:
    int count_;
    wchar_t** values_;
};

PointRule point_rule(Arguments& args);
Rgb rgb(Arguments& args);

struct SceneCommand {
    const wchar_t* name;
    const char* arguments;
    std::unique_ptr<Scene> (*create)(Arguments&);
    bool uses_detector = false;
};

// 单场景入口直接读取参数，综合入口按场景名分派。旧检测命令还可从检测方式开始。
int run_cli(int argc, wchar_t** argv, const char* program,
            std::initializer_list<const SceneCommand*> commands,
            const SceneCommand* legacy_detection = nullptr);

} // wow::cli 命名空间
