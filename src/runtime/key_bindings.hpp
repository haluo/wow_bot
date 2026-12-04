#pragma once

#include "interaction.hpp"
#include <array>
#include <string_view>

namespace wow {

GameKey parse_game_key(std::wstring_view name);
const char* game_key_name(GameKey key);

class KeyBindings {
public:
    KeyBindings();
    void bind(GameKey key, std::wstring_view physical);
    unsigned short resolve(GameKey key) const;
private:
    std::array<unsigned short, static_cast<std::size_t>(GameKey::Jump) + 1> keys_{};
};

} // wow 命名空间
