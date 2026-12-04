#pragma once

#include "runtime/action_executor.hpp"
#include "runtime/key_bindings.hpp"
#include "window_target.hpp"
#include <exception>

namespace wow {

// 采集和发送共用绑定的窗口。计时器独立于采集线程，析构时等候回调退出。
class WindowActions final : public ActionExecutor {
public:
    WindowActions(const std::wstring& title, KeyBindings bindings, bool (*stopping)());
    ~WindowActions() override;
    WindowActions(const WindowActions&) = delete;
    WindowActions& operator=(const WindowActions&) = delete;
    Frame capture() const;
    void advance(SceneTime now) override;
    void submit(const ActionRequest& request, SceneTime now) override;
    void cancel() override;
private:
    bool foreground() const;
    bool belongs(HWND recipient) const;
    void key(GameKey key, bool down);
    void click(const ClickRequest& request);
    void release_mouse();
    void poll();
    static void CALLBACK on_timer(PTP_CALLBACK_INSTANCE, void* context, PTP_TIMER);

    HWND window_;
    DWORD process_ = 0, thread_;
    KeyBindings bindings_;
    bool (*stopping_)();
    ActionTimeline timeline_;
    HWND key_recipient_ = nullptr;
    struct MouseRelease { HWND recipient; UINT message; LPARAM point; };
    std::optional<MouseRelease> mouse_release_;
    SRWLOCK lock_ = SRWLOCK_INIT;
    PTP_TIMER timer_;
    std::exception_ptr timer_error_;
};

} // wow 命名空间
