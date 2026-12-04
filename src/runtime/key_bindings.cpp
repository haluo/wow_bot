#include "runtime/key_bindings.hpp"
#include <windows.h>
#include <algorithm>
#include <stdexcept>

namespace wow {
namespace {
struct Binding {
    GameKey key;
    std::string_view name;
    unsigned short physical;
};
constexpr Binding bindings[] = {
    {GameKey::Interact, "Interact", 'F'}, {GameKey::Skill1, "Skill1", '1'},
    {GameKey::MoveForward, "MoveForward", 'W'}, {GameKey::MoveBackward, "MoveBackward", 'S'},
    {GameKey::TurnLeft, "TurnLeft", 'A'}, {GameKey::TurnRight, "TurnRight", 'D'},
    {GameKey::StrafeLeft, "StrafeLeft", 'Q'}, {GameKey::StrafeRight, "StrafeRight", 'E'},
    {GameKey::Jump, "Jump", VK_SPACE}
};

unsigned short parse_physical(std::wstring_view name) {
    if (name.size() == 1) {
        const wchar_t c = name.front();
        if ((c >= L'A' && c <= L'Z') || (c >= L'0' && c <= L'9')) return static_cast<unsigned short>(c);
        if (c >= L'a' && c <= L'z') return static_cast<unsigned short>(c - L'a' + L'A');
    }
    if (name.size() > 1 && name.front() == L'F')
        for (int i = 1; i <= 12; ++i)
            if (name.substr(1) == std::to_wstring(i)) return static_cast<unsigned short>(VK_F1 + i - 1);
    if (name == L"Space") return VK_SPACE;
    if (name == L"Up") return VK_UP;
    if (name == L"Down") return VK_DOWN;
    if (name == L"Left") return VK_LEFT;
    if (name == L"Right") return VK_RIGHT;
    throw std::invalid_argument("绑定须为字母、数字、F1 到 F12、Space 或方向键 Up/Down/Left/Right");
}
} // 匿名命名空间

GameKey parse_game_key(std::wstring_view name) {
    for (const auto& b : bindings)
        if (std::equal(name.begin(), name.end(), b.name.begin(), b.name.end())) return b.key;
    throw std::invalid_argument("未知的逻辑动作，请查看 --help");
}

const char* game_key_name(GameKey key) {
    for (const auto& b : bindings) if (b.key == key) return b.name.data();
    throw std::invalid_argument("未知的逻辑动作");
}

KeyBindings::KeyBindings() {
    for (const auto& b : bindings) keys_.at(static_cast<std::size_t>(b.key)) = b.physical;
}

void KeyBindings::bind(GameKey key, std::wstring_view physical) {
    keys_.at(static_cast<std::size_t>(key)) = parse_physical(physical);
}

unsigned short KeyBindings::resolve(GameKey key) const {
    return keys_.at(static_cast<std::size_t>(key));
}

} // wow 命名空间
