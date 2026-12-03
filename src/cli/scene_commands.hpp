#pragma once

#include "runtime/scene_runner.hpp"
#include <cstdio>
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

using SceneFactory = std::unique_ptr<Scene> (*)(Arguments&);
SceneFactory select_scene(Arguments& args);
void print_usage(std::FILE* out);

} // wow::cli 命名空间
