#pragma once

#include "device_control.h"

#include <array>
#include <string_view>

namespace free_magic {

struct KeyboardModel {
    std::wstring_view productId;
    const wchar_t* number;
    const wchar_t* description;
    bool hasFilter;
};

inline constexpr KeyboardModel a1843Keyboard{L"026C", L"A1843", L"С цифровым блоком", true};
inline constexpr KeyboardModel a1644Keyboard{L"0267", L"A1644", L"Без цифрового блока", false};
inline constexpr std::array keyboardModels{&a1843Keyboard, &a1644Keyboard};

struct KeyboardPresence {
    const KeyboardModel* model = nullptr;
    Transport transport = Transport::unknown;
};

KeyboardPresence detectedMagicKeyboard();
bool testKeyboardDeviceTargets();

} // namespace free_magic
