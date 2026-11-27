#pragma once

namespace free_magic {

enum class Key : unsigned short {
    e = 0x08, p = 0x13, enter = 0x28, escape, backspace, space = 0x2c, equal = 0x2e,
    grave = 0x35,
    caps_lock = 0x39, f1 = 0x3a, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12,
    print_screen = 0x46, scroll_lock, pause, insert, home, page_up, forward_delete,
    end, page_down, right, left, down, up, num_lock,
    non_us_backslash = 0x64, menu, keypad_equal = 0x67, f13, f14, f15, f16, f17, f18, f19,
    keypad_equal_as400 = 0x86, clear = 0x9c,
    left_control = 0xe0, left_shift, left_alt, left_windows,
    right_control, right_shift, right_alt, right_windows,
    fn = 0x100, eject,
};

constexpr bool isKeypadEqual(Key key) noexcept
{
    return key == Key::keypad_equal || key == Key::keypad_equal_as400;
}

constexpr Key standardExtendedKey(Key key) noexcept
{
    switch (key) {
    case Key::f13: return Key::print_screen;
    case Key::f14: return Key::scroll_lock;
    case Key::f15: return Key::pause;
    default: return key;
    }
}

} // namespace free_magic
