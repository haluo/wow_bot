#pragma once

#include "interaction.hpp"
#include <functional>
#include <optional>

namespace wow {

using SceneTime = std::chrono::steady_clock::time_point;
constexpr auto max_key_hold = std::chrono::milliseconds(2000);
void validate_hold(std::chrono::milliseconds duration);

class ActionExecutor {
public:
    virtual ~ActionExecutor() = default;
    virtual void advance(SceneTime now) = 0;
    virtual void submit(const ActionRequest& request, SceneTime now) = 0;
    virtual void cancel() = 0;
};

// 回放使用帧时间，窗口执行器使用实时时钟。按键输出失败时回调应抛出异常。
class ActionTimeline final : public ActionExecutor {
public:
    using KeyOutput = std::function<void(GameKey, bool down)>;
    using ClickOutput = std::function<void(const ClickRequest&)>;
    ActionTimeline(KeyOutput key, ClickOutput click);
    void advance(SceneTime now) override;
    void submit(const ActionRequest& request, SceneTime now) override;
    void cancel() override;
private:
    KeyOutput key_;
    ClickOutput click_;
    std::optional<GameKey> held_;
    SceneTime deadline_{};
};

} // wow 命名空间
