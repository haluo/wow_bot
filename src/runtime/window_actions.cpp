#include "runtime/window_actions.hpp"
#include <cstdio>
#include <stdexcept>
#include <system_error>

namespace wow {
namespace {
struct Lock {
    SRWLOCK& lock;
    explicit Lock(SRWLOCK& value) : lock(value) { AcquireSRWLockExclusive(&lock); }
    ~Lock() { ReleaseSRWLockExclusive(&lock); }
};

void post(HWND target, UINT message, WPARAM key, LPARAM data) {
    if (!PostMessageW(target, message, key, data))
        throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), "投递窗口输入失败");
}
} // 匿名命名空间

WindowActions::WindowActions(const std::wstring& title, KeyBindings bindings, bool (*stopping)())
    : window_(find_capture_window(title)), thread_(GetWindowThreadProcessId(window_, &process_)),
      bindings_(bindings), stopping_(stopping),
      timeline_([this](GameKey k, bool down) { key(k, down); },
                [this](const ClickRequest& request) { click(request); }) {
    if (!thread_) throw std::runtime_error("目标窗口已关闭");
    timer_ = CreateThreadpoolTimer(on_timer, this, nullptr);
    if (!timer_) throw std::runtime_error("无法建立按键释放计时器");
    FILETIME due{};
    SetThreadpoolTimer(timer_, &due, 10, 0);
}

WindowActions::~WindowActions() {
    SetThreadpoolTimer(timer_, nullptr, 0, 0);
    WaitForThreadpoolTimerCallbacks(timer_, TRUE);
    CloseThreadpoolTimer(timer_);
    try { cancel(); }
    catch (const std::exception& error) { std::fprintf(stderr, "%s\n", error.what()); }
}

bool WindowActions::belongs(HWND recipient) const {
    DWORD pid{};
    return recipient && GetWindowThreadProcessId(window_, &pid) == thread_ && pid == process_ &&
           (recipient == window_ || IsChild(window_, recipient));
}

bool WindowActions::foreground() const {
    return (!stopping_ || !stopping_()) && GetForegroundWindow() == window_ && belongs(window_) &&
           IsWindowVisible(window_) && !IsIconic(window_);
}

Frame WindowActions::capture() const {
    if (!foreground()) throw std::runtime_error("等待目标窗口进入前台");
    auto frame = capture_window(window_);
    if (!foreground()) throw std::runtime_error("采集中目标窗口失去焦点");
    return frame;
}

void WindowActions::key(GameKey action, bool down) {
    HWND recipient = key_recipient_;
    if (down) {
        GUITHREADINFO info{sizeof(info)};
        if (!foreground() || !GetGUIThreadInfo(thread_, &info) || !belongs(info.hwndFocus))
            throw std::runtime_error("目标窗口没有键盘焦点");
        recipient = info.hwndFocus;
    } else if (!belongs(recipient)) {
        key_recipient_ = nullptr;
        return;
    }
    const auto vk = bindings_.resolve(action);
    const UINT scan = MapVirtualKeyExW(vk, MAPVK_VK_TO_VSC_EX, GetKeyboardLayout(thread_));
    const DWORD flags = 1u | ((scan & 0xffu) << 16) | ((scan & 0xff00u) ? (1u << 24) : 0u)
                        | (down ? 0u : 0xc0000000u);
    post(recipient, down ? WM_KEYDOWN : WM_KEYUP, vk, static_cast<LPARAM>(flags));
    key_recipient_ = down ? recipient : nullptr;
}

void WindowActions::release_mouse() {
    if (!mouse_release_) return;
    const auto& up = *mouse_release_;
    if (belongs(up.recipient)) post(up.recipient, up.message, 0, up.point);
    mouse_release_.reset();
}

void WindowActions::click(const ClickRequest& request) {
    POINT pixel{request.position.x, request.position.y};
    RECT client{};
    if (!GetClientRect(window_, &client) || !PtInRect(&client, pixel) || !ClientToScreen(window_, &pixel))
        throw std::runtime_error("点击位置超出目标客户区");
    HWND recipient = WindowFromPoint(pixel);
    if (!foreground() || !belongs(recipient) || !ScreenToClient(recipient, &pixel) ||
        pixel.x < 0 || pixel.y < 0 || pixel.x > 32767 || pixel.y > 32767)
        throw std::runtime_error("点击位置不在目标窗口的可见区域");
    const auto point = MAKELPARAM(pixel.x, pixel.y);
    const bool right = request.button == MouseButton::Right;
    post(recipient, right ? WM_RBUTTONDOWN : WM_LBUTTONDOWN, right ? MK_RBUTTON : MK_LBUTTON, point);
    mouse_release_ = MouseRelease{recipient, right ? UINT(WM_RBUTTONUP) : UINT(WM_LBUTTONUP), point};
    release_mouse();
}

void WindowActions::poll() {
    release_mouse();
    if (key_recipient_ && !foreground()) timeline_.cancel();
    else timeline_.advance(std::chrono::steady_clock::now());
}

void CALLBACK WindowActions::on_timer(PTP_CALLBACK_INSTANCE, void* context, PTP_TIMER) {
    auto& self = *static_cast<WindowActions*>(context);
    Lock guard(self.lock_);
    try { self.poll(); }
    catch (...) { self.timer_error_ = std::current_exception(); }
}

void WindowActions::advance(SceneTime) {
    Lock guard(lock_);
    if (timer_error_) std::rethrow_exception(timer_error_);
    poll();
}

void WindowActions::submit(const ActionRequest& request, SceneTime) {
    Lock guard(lock_);
    if (timer_error_) std::rethrow_exception(timer_error_);
    poll();
    if (!foreground()) throw std::runtime_error("执行动作前目标窗口失去焦点");
    timeline_.submit(request, std::chrono::steady_clock::now());
}

void WindowActions::cancel() {
    Lock guard(lock_);
    timeline_.cancel();
    release_mouse();
}

} // wow 命名空间
