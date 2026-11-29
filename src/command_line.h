#pragma once

#include <string_view>

namespace free_magic {

constexpr std::wstring_view trim_command_line(std::wstring_view line)
{
    constexpr auto whitespace = L" \t";
    const auto first = line.find_first_not_of(whitespace);
    if (first == std::wstring_view::npos) return {};
    return line.substr(first, line.find_last_not_of(whitespace) - first + 1);
}

} // namespace free_magic
