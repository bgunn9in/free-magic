#pragma once

#include <array>
#include <cstddef>

namespace free_magic {

enum class ProfileKeyKind { fixed, modifier, function, eject, clear };

struct ProfileKey {
    const wchar_t* legend = nullptr;
    int units = 4;
    ProfileKeyKind kind = ProfileKeyKind::fixed;
    int index = 0;
};

struct ProfileKeyPosition { int x, y, width, height; };

inline constexpr ProfileKeyPosition profileKeyboardPlate{204, 179, 804, 245};

template<typename Visit>
constexpr void visit_profile_keys(Visit visit)
{
    using enum ProfileKeyKind;
    using Row = std::array<ProfileKey, 15>;
    constexpr auto f = [](const wchar_t* legend, int index) { return ProfileKey{legend, 4, function, index}; };
    constexpr auto m = [](const wchar_t* legend, int units, int index) { return ProfileKey{legend, units, modifier, index}; };
    constexpr Row main[]{
        {{{L"Esc"}, f(L"F1", 0), f(L"F2", 1), f(L"F3", 2), f(L"F4", 3), f(L"F5", 4), f(L"F6", 5),
            f(L"F7", 6), f(L"F8", 7), f(L"F9", 8), f(L"F10", 9), f(L"F11", 10), f(L"F12", 11), {L"⏏", 4, eject}}},
        {{{L"§"}, {L"1"}, {L"2"}, {L"3"}, {L"4"}, {L"5"}, {L"6"}, {L"7"}, {L"8"}, {L"9"}, {L"0"}, {L"−"}, {L"="}, {L"⌫", 7}}},
        {{{L"Tab", 6}, {L"Q"}, {L"W"}, {L"E"}, {L"R"}, {L"T"}, {L"Y"}, {L"U"}, {L"I"}, {L"O"}, {L"P"}, {L"["}, {L"]"}, {L"\\", 5}}},
        {{m(L"Caps Lock", 7, 8), {L"A"}, {L"S"}, {L"D"}, {L"F"}, {L"G"}, {L"H"}, {L"J"}, {L"K"}, {L"L"},
            {L";"}, {L"'"}, {L"Return", 9}}},
        {{m(L"Shift", 8, 1), {L"Z"}, {L"X"}, {L"C"}, {L"V"}, {L"B"}, {L"N"}, {L"M"}, {L","}, {L"."}, {L"/"}, m(L"Shift", 11, 5)}},
        {{m(L"Ctrl", 5, 0), m(L"Option", 6, 2), m(L"⌘ Cmd", 6, 3), {L"Space", 22},
            m(L"⌘ Cmd", 6, 7), m(L"Option", 6, 6), m(L"Ctrl", 5, 4)}}
    };
    constexpr Row nav[]{
        {{f(L"F13", 12), f(L"F14", 13), f(L"F15", 14)}},
        {{m(L"Fn", 4, 9), {L"↖"}, {L"⇞"}}},
        {{{L"⌦"}, {L"↘"}, {L"⇟"}}},
        {},
        {{{L""}, {L"↑"}, {L""}}},
        {{{L"←"}, {L"↓"}, {L"→"}}}
    };
    constexpr Row number[]{
        {{f(L"F16", 15), f(L"F17", 16), f(L"F18", 17), f(L"F19", 18)}},
        {{{L"⌧", 4, clear}, {L"="}, {L"/"}, {L"*"}}},
        {{{L"7"}, {L"8"}, {L"9"}, {L"−"}}},
        {{{L"4"}, {L"5"}, {L"6"}, {L"+"}}},
        {{{L"1"}, {L"2"}, {L"3"}, {L"↵"}}},
        {{{L"0", 8}, {L"."}, {L""}}}
    };
    for (int row = 0; row < 6; ++row) {
        const auto place = [&](const Row& keys, int origin, int width) {
            int total = 0;
            for (const auto& key : keys) if (key.legend) total += key.units;
            int used = 0;
            for (const auto& key : keys) {
                if (!key.legend) break;
                const int left = width * used / total;
                used += key.units;
                if (!*key.legend) continue;
                const int height = row == 4 && key.legend[0] == L'↵' ? 75 : 36;
                visit(key, ProfileKeyPosition{origin + left, 186 + row * 39, width * used / total - left - 4, height});
            }
        };
        place(main[row], 211, 532);
        place(nav[row], 747, 108);
        place(number[row], 859, 146);
    }
}

} // namespace free_magic
