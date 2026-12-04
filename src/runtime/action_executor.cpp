#include "runtime/action_executor.hpp"
#include <stdexcept>
#include <utility>

namespace wow {

void validate_hold(std::chrono::milliseconds duration) {
    if (duration.count() <= 0 || duration > max_key_hold)
        throw std::invalid_argument("按住时间须在 1 到 2000 毫秒之间");
}

ActionTimeline::ActionTimeline(KeyOutput key, ClickOutput click)
    : key_(std::move(key)), click_(std::move(click)) {}

void ActionTimeline::advance(SceneTime now) {
    if (held_ && now >= deadline_) cancel();
}

void ActionTimeline::cancel() {
    if (!held_) return;
    key_(*held_, false);
    held_.reset();
}

void ActionTimeline::submit(const ActionRequest& request, SceneTime now) {
    const auto* hold = std::get_if<KeyHold>(&request);
    if (hold) validate_hold(hold->duration);
    advance(now);
    if (hold && held_ == hold->key) return;
    cancel();
    if (const auto* click = std::get_if<ClickRequest>(&request)) {
        click_(*click);
        return;
    }
    const auto key = hold ? hold->key : std::get<KeyTap>(request).key;
    key_(key, true);
    held_ = key;
    deadline_ = hold ? now + hold->duration : now;
    if (!hold) cancel();
}

} // wow 命名空间
