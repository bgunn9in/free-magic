#pragma once

#include <atomic>
#include <string>
#include <string_view>

namespace free_magic {

enum class UpdateChannel : unsigned { stable, beta, development, custom, count };
inline constexpr unsigned maxUpdateSchedule = 4;
inline constexpr int update_size_unknown = -1;
inline constexpr int update_verifying = -2;

struct UpdateOptions {
    std::wstring address;
    unsigned schedule = 0;
    UpdateChannel channel = UpdateChannel::stable;
};

struct UpdateRelease {
    std::wstring version;
    std::wstring page;
};

bool valid_update_url(std::wstring_view url);
bool valid_update_address(const UpdateOptions& options);
std::wstring update_feed(const UpdateOptions& options);
std::wstring encode_update_options(const UpdateOptions& options);
UpdateOptions decode_update_options(std::wstring_view saved, std::wstring_view defaultAddress);
UpdateRelease check_update(std::wstring_view feed);
bool download_update(std::wstring_view url, const wchar_t* destination, std::atomic<int>* progress = nullptr);
bool newer_release(std::wstring_view candidate, std::wstring_view baseline);
bool testUpdateCheck();

} // namespace free_magic
