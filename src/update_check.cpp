#include <windows.h>
#include <winhttp.h>

#include "update_check.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>
#include <optional>

namespace free_magic {
namespace {

using Version = std::array<unsigned, 4>;
constexpr std::array<std::wstring_view, 3> channelFeeds{L"stable.txt", L"beta.txt", L"development.txt"};
constexpr DWORD maximumInstallerSize = 64 * 1024 * 1024;

constexpr int download_percent(DWORD received, DWORD expected)
{
    return expected && expected <= maximumInstallerSize
        ? static_cast<int>(static_cast<std::uint64_t>(std::min(received, expected)) * 100 / expected)
        : update_size_unknown;
}

std::optional<Version> parse_version(std::wstring_view text)
{
    Version result{};
    for (auto& number : result) {
        size_t length = 0;
        while (length < text.size() && text[length] >= L'0' && text[length] <= L'9') {
            if (++length > 5) return std::nullopt;
            number = number * 10 + (text[length - 1] - L'0');
        }
        if (!length || number > 65535) return std::nullopt;
        text.remove_prefix(length);
        if (&number == &result.back()) return text.empty() ? std::optional(result) : std::nullopt;
        if (text.empty() || text.front() != L'.') return std::nullopt;
        text.remove_prefix(1);
    }
    return std::nullopt;
}

bool crack_url(std::wstring_view url, URL_COMPONENTS& parts)
{
    if (url.empty() || url.size() > 2048 || !url.starts_with(L"https://") ||
        url.find_first_of(L" \t\r\n#\\") != url.npos || url.find(L'\0') != url.npos) return false;
    parts = {sizeof(parts)};
    parts.dwHostNameLength = parts.dwUserNameLength = parts.dwPasswordLength =
        parts.dwUrlPathLength = parts.dwExtraInfoLength = DWORD(-1);
    return WinHttpCrackUrl(url.data(), static_cast<DWORD>(url.size()), ICU_REJECT_USERPWD, &parts) &&
        parts.nScheme == INTERNET_SCHEME_HTTPS && parts.dwHostNameLength && parts.nPort &&
        !parts.dwUserNameLength && !parts.dwPasswordLength;
}

UpdateRelease parse_feed(std::string_view bytes)
{
    if (bytes.starts_with("\xef\xbb\xbf")) bytes.remove_prefix(3);
    if (bytes.empty() || bytes.find('\0') != bytes.npos) return {};
    std::wstring text(bytes.size(), L'\0');
    const auto length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes.data(),
        static_cast<int>(bytes.size()), text.data(), static_cast<int>(text.size()));
    if (!length) return {};
    text.resize(length);
    const auto split = text.find(L'\n');
    if (split == text.npos) return {};
    auto version = text.substr(0, split);
    if (version.ends_with(L'\r')) version.pop_back();
    auto page = text.substr(split + 1);
    if (page.ends_with(L'\n')) page.pop_back();
    if (page.ends_with(L'\r')) page.pop_back();
    if (!parse_version(version) || !valid_update_url(page)) return {};
    return {std::move(version), std::move(page)};
}

struct CloseHttp {
    void operator()(void* value) const { WinHttpCloseHandle(value); }
};
using HttpHandle = std::unique_ptr<void, CloseHttp>;

struct HttpResponse {
    HttpHandle session, connection, request;
};

HttpResponse open_response(std::wstring_view url, DWORD redirect, int timeout)
{
    URL_COMPONENTS parts{};
    if (!crack_url(url, parts)) return {};
    const std::wstring host(parts.lpszHostName, parts.dwHostNameLength);
    std::wstring path = parts.dwUrlPathLength ? std::wstring(parts.lpszUrlPath, parts.dwUrlPathLength) : L"/";
    if (parts.dwExtraInfoLength) path.append(parts.lpszExtraInfo, parts.dwExtraInfoLength);
    HttpResponse response;
    response.session.reset(WinHttpOpen(L"Free Magic Update", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
        WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0));
    if (!response.session || !WinHttpSetTimeouts(response.session.get(), timeout, timeout, timeout, timeout)) return {};
    response.connection.reset(WinHttpConnect(response.session.get(), host.c_str(), parts.nPort, 0));
    if (!response.connection) return {};
    response.request.reset(WinHttpOpenRequest(response.connection.get(), L"GET", path.c_str(), nullptr,
        WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE));
    const auto request = response.request.get();
    DWORD disable = WINHTTP_DISABLE_COOKIES | WINHTTP_DISABLE_AUTHENTICATION;
    DWORD status = 0;
    DWORD size = sizeof(status);
    if (!request || !WinHttpSetOption(request, WINHTTP_OPTION_REDIRECT_POLICY, &redirect, sizeof(redirect)) ||
        !WinHttpSetOption(request, WINHTTP_OPTION_DISABLE_FEATURE, &disable, sizeof(disable)) ||
        !WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
        !WinHttpReceiveResponse(request, nullptr) ||
        !WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
            WINHTTP_HEADER_NAME_BY_INDEX, &status, &size, WINHTTP_NO_HEADER_INDEX) || status != 200) return {};
    return response;
}

} // namespace

bool valid_update_url(std::wstring_view url)
{
    URL_COMPONENTS parts{};
    return crack_url(url, parts);
}

bool valid_update_address(const UpdateOptions& options)
{
    if (options.address.empty()) return true;
    if (!valid_update_url(options.address)) return false;
    return options.channel == UpdateChannel::custom ||
        (options.address.find(L'?') == std::wstring::npos && options.address.size() <= 2000);
}

std::wstring update_feed(const UpdateOptions& options)
{
    if (options.address.empty() || !valid_update_address(options)) return {};
    if (options.channel == UpdateChannel::custom) return options.address;
    const auto channel = static_cast<unsigned>(options.channel);
    if (channel >= channelFeeds.size()) return {};
    auto feed = options.address;
    if (!feed.ends_with(L'/')) feed += L'/';
    feed += channelFeeds[channel];
    return feed;
}

std::wstring encode_update_options(const UpdateOptions& options)
{
    return std::to_wstring(options.schedule) + L" " +
        std::to_wstring(static_cast<unsigned>(options.channel)) + L" " + options.address;
}

UpdateOptions decode_update_options(std::wstring_view saved, std::wstring_view defaultAddress)
{
    UpdateOptions defaults{std::wstring(defaultAddress)};
    if (saved.size() < 2 || saved[0] < L'0' || saved[0] > L'0' + maxUpdateSchedule || saved[1] != L' ') return defaults;
    UpdateOptions options{{}, static_cast<unsigned>(saved[0] - L'0'), UpdateChannel::custom};
    saved.remove_prefix(2);
    if (saved.size() >= 2 && saved[0] >= L'0' && saved[0] <= L'3' && saved[1] == L' ') {
        options.channel = static_cast<UpdateChannel>(saved[0] - L'0');
        saved.remove_prefix(2);
    }
    options.address = saved;
    if (options.address.empty() && options.channel != UpdateChannel::custom) options.address = defaultAddress;
    return valid_update_address(options) ? options : defaults;
}

bool newer_release(std::wstring_view candidate, std::wstring_view baseline)
{
    const auto next = parse_version(candidate);
    const auto current = parse_version(baseline);
    return next && current && *next > *current;
}

UpdateRelease check_update(std::wstring_view feed)
{
    const auto response = open_response(feed, WINHTTP_OPTION_REDIRECT_POLICY_NEVER, 3000);
    if (!response.request) return {};

    std::array<char, 8193> buffer{};
    DWORD received = 0, total = 0;
    const auto started = GetTickCount64();
    do {
        if (!WinHttpReadData(response.request.get(), buffer.data() + total, static_cast<DWORD>(buffer.size()) - total,
                &received)) return {};
        total += received;
        if (total == buffer.size() || GetTickCount64() - started > 12000) return {};
    } while (received);
    return parse_feed(std::string_view(buffer.data(), total));
}

bool download_update(std::wstring_view url, const wchar_t* destination, std::atomic<int>* progress)
{
    const auto response = open_response(url, WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP, 10000);
    if (!response.request) return false;
    DWORD expected = 0;
    if (progress) {
        DWORD size = sizeof(expected);
        if (!WinHttpQueryHeaders(response.request.get(), WINHTTP_QUERY_CONTENT_LENGTH | WINHTTP_QUERY_FLAG_NUMBER,
                WINHTTP_HEADER_NAME_BY_INDEX, &expected, &size, WINHTTP_NO_HEADER_INDEX)) expected = 0;
        progress->store(download_percent(0, expected), std::memory_order_relaxed);
    }
    const auto file = CreateFileW(destination, GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    const auto start = GetTickCount64();
    std::array<char, 65536> buffer;
    DWORD total = 0;
    bool completed = false;
    while (GetTickCount64() - start < 120000) {
        DWORD received = 0, written = 0;
        if (!WinHttpReadData(response.request.get(), buffer.data(), static_cast<DWORD>(buffer.size()), &received)) break;
        if (!received) { completed = total != 0; break; }
        total += received;
        if (total > maximumInstallerSize || !WriteFile(file, buffer.data(), received, &written, nullptr) || written != received) break;
        if (progress) progress->store(download_percent(total, expected), std::memory_order_relaxed);
    }
    const bool closed = CloseHandle(file);
    return completed && closed;
}

bool testUpdateCheck()
{
    static_assert(download_percent(0, 0) == update_size_unknown);
    static_assert(download_percent(maximumInstallerSize / 2, maximumInstallerSize) == 50);
    static_assert(download_percent(8, 6) == 100);
    static_assert(download_percent(10, maximumInstallerSize + 1) == update_size_unknown);
    const auto release = parse_feed("\xef\xbb\xbf" "0.1.0.15\r\nhttps://example.test/releases/15\r\n");
    const auto legacy = decode_update_options(L"2 https://example.test/legacy", L"https://example.test/updates");
    const UpdateOptions beta{L"https://example.test/updates/", 3, UpdateChannel::beta};
    const auto restored = decode_update_options(encode_update_options(beta), L"");
    const auto everyTwoDays = decode_update_options(L"4 0 ", L"https://example.test/updates");
    return release.version == L"0.1.0.15" && release.page == L"https://example.test/releases/15" &&
        legacy.channel == UpdateChannel::custom && legacy.schedule == 2 &&
        update_feed(legacy) == L"https://example.test/legacy" &&
        restored.channel == UpdateChannel::beta && restored.schedule == 3 &&
        everyTwoDays.channel == UpdateChannel::stable && everyTwoDays.schedule == 4 &&
        update_feed(restored) == L"https://example.test/updates/beta.txt" &&
        update_feed(decode_update_options(L"", L"https://example.test/updates")) ==
            L"https://example.test/updates/stable.txt" &&
        update_feed(decode_update_options(L"1 2 ", L"https://example.test")) ==
            L"https://example.test/development.txt" &&
        !valid_update_address({L"https://example.test/?lookup=1", 0, UpdateChannel::stable}) &&
        newer_release(L"0.1.0.15", L"0.1.0.14") && !newer_release(L"0.1.0.14", L"0.1.0.14") &&
        !newer_release(L"65536.0.0.0", L"0.1.0.14") &&
        parse_feed("0.1.0.15\nhttp://example.test/").version.empty() &&
        parse_feed("0.1.0.15\nhttps://example.test/\nextra").version.empty() &&
        !valid_update_url(L"https://user:pass@example.test/") && !valid_update_url(L"https://example.test/#fragment");
}

} // namespace free_magic
