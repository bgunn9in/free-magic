#include "update_install.h"
#include "update_check.h"

#include <objbase.h>
#include <shellapi.h>
#include <wincrypt.h>
#include <wintrust.h>
#include <softpub.h>

#include <array>
#include <thread>
#include <vector>

namespace free_magic {
namespace {

constexpr wchar_t stagingPrefix[] = L"FreeMagic-";
constexpr wchar_t installerName[] = L"\\FreeMagicSetup.exe";
constexpr wchar_t ownerName[] = L"\\Owner";

std::wstring temporary_directory()
{
    wchar_t folder[MAX_PATH]{};
    const auto length = GetTempPathW(ARRAYSIZE(folder), folder);
    return length && length < ARRAYSIZE(folder) ? std::wstring(folder, length) : std::wstring{};
}

bool delete_installer(const std::wstring& path)
{
    return path.empty() || DeleteFileW(path.c_str()) || GetLastError() == ERROR_FILE_NOT_FOUND;
}

bool publisher_matches(PCCERT_CONTEXT signer, std::wstring_view expected)
{
    std::array<BYTE, 32> hash{};
    DWORD size = static_cast<DWORD>(hash.size());
    if (!signer || expected.size() != hash.size() * 2 ||
        !CryptHashCertificate2(L"SHA256", 0, nullptr, signer->pbCertEncoded, signer->cbCertEncoded, hash.data(), &size) ||
        size != hash.size()) return false;
    constexpr wchar_t digits[] = L"0123456789abcdef";
    std::array<wchar_t, hash.size() * 2> letter{};
    for (std::size_t i = 0; i < hash.size(); ++i) {
        letter[2 * i] = digits[hash[i] >> 4];
        letter[2 * i + 1] = digits[hash[i] & 15];
    }
    return CompareStringOrdinal(letter.data(), static_cast<int>(letter.size()), expected.data(),
        static_cast<int>(expected.size()), TRUE) == CSTR_EQUAL;
}

bool version_matches(const wchar_t* path, std::wstring_view expected)
{
    DWORD unused = 0;
    const auto size = GetFileVersionInfoSizeExW(FILE_VER_GET_NEUTRAL, path, &unused);
    if (!size) return false;
    std::vector<char> data(size);
    if (!GetFileVersionInfoExW(FILE_VER_GET_NEUTRAL, path, 0, size, data.data())) return false;
    void* value = nullptr;
    UINT count = 0;
    if (!VerQueryValueW(data.data(), L"\\", &value, &count) || count < sizeof(VS_FIXEDFILEINFO)) return false;
    const auto info = static_cast<VS_FIXEDFILEINFO*>(value);
    if (info->dwSignature != VS_FFI_SIGNATURE) return false;
    const auto actual = std::to_wstring(HIWORD(info->dwFileVersionMS)) + L'.' +
        std::to_wstring(LOWORD(info->dwFileVersionMS)) + L'.' + std::to_wstring(HIWORD(info->dwFileVersionLS)) +
        L'.' + std::to_wstring(LOWORD(info->dwFileVersionLS));
    return actual == expected;
}

} // namespace

bool verify_update_installer(const wchar_t* path, HANDLE file, std::wstring_view version, std::wstring_view publisher)
{
    if (file == INVALID_HANDLE_VALUE || publisher.size() != 64) return false;
    WINTRUST_FILE_INFO package{sizeof(package), path, file, nullptr};
    WINTRUST_DATA trust{sizeof(trust)};
    trust.dwUIChoice = WTD_UI_NONE;
    trust.fdwRevocationChecks = WTD_REVOKE_WHOLECHAIN;
    trust.dwUnionChoice = WTD_CHOICE_FILE;
    trust.pFile = &package;
    trust.dwStateAction = WTD_STATEACTION_VERIFY;
    trust.dwProvFlags = WTD_REVOCATION_CHECK_CHAIN_EXCLUDE_ROOT | WTD_DISABLE_MD2_MD4;
    GUID action = WINTRUST_ACTION_GENERIC_VERIFY_V2;
    bool valid = false;
    const auto noInteractiveWindow = reinterpret_cast<HWND>(INVALID_HANDLE_VALUE);
    if (WinVerifyTrust(noInteractiveWindow, &action, &trust) == ERROR_SUCCESS) {
        const auto provider = WTHelperProvDataFromStateData(trust.hWVTStateData);
        const auto signer = provider ? WTHelperGetProvSignerFromChain(provider, 0, FALSE, 0) : nullptr;
        const auto certificate = signer ? WTHelperGetProvCertFromChain(signer, 0) : nullptr;
        valid = certificate && publisher_matches(certificate->pCert, publisher);
    }
    trust.dwStateAction = WTD_STATEACTION_CLOSE;
    WinVerifyTrust(noInteractiveWindow, &action, &trust);
    return valid && version_matches(path, version);
}

UpdateInstaller::~UpdateInstaller()
{
    if (file_ != INVALID_HANDLE_VALUE) CloseHandle(file_);
    const bool removed = delete_installer(path_);
    if (owner_ != INVALID_HANDLE_VALUE) CloseHandle(owner_);
    if (removed && !directory_.empty()) {
        if (!ownerPath_.empty()) DeleteFileW(ownerPath_.c_str());
        RemoveDirectoryW(directory_.c_str());
    }
}

void UpdateInstaller::cleanupAbandoned()
{
    const auto root = temporary_directory();
    if (root.empty()) return;
    WIN32_FIND_DATAW entry{};
    const auto search = FindFirstFileW((root + stagingPrefix + L"{*}").c_str(), &entry);
    if (search == INVALID_HANDLE_VALUE) return;
    const std::unique_ptr<void, decltype(&FindClose)> closeSearch(search, FindClose);
    do {
        const std::wstring_view name(entry.cFileName);
        if ((entry.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) != FILE_ATTRIBUTE_DIRECTORY ||
            !name.starts_with(stagingPrefix)) continue;
        const auto suffix = name.substr(ARRAYSIZE(stagingPrefix) - 1);
        GUID id{};
        if (suffix.size() != 38 || FAILED(CLSIDFromString(suffix.data(), &id))) continue;
        const auto directory = root + entry.cFileName;
        const auto ownerPath = directory + ownerName;
        const auto path = directory + installerName;
        const auto folder = CreateFileW(directory.c_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
            OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_BACKUP_SEMANTICS, nullptr);
        if (folder == INVALID_HANDLE_VALUE) continue;
        FILE_ATTRIBUTE_TAG_INFO attributes{};
        bool removed = false;
        if (GetFileInformationByHandleEx(folder, FileAttributeTagInfo, &attributes, sizeof(attributes)) &&
            (attributes.FileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) == FILE_ATTRIBUTE_DIRECTORY) {
            const auto owner = CreateFileW(ownerPath.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
            if (owner != INVALID_HANDLE_VALUE) {
                if (GetFileInformationByHandleEx(owner, FileAttributeTagInfo, &attributes, sizeof(attributes)) &&
                    !(attributes.FileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT))) {
                    removed = delete_installer(path);
                }
                CloseHandle(owner);
                if (removed) DeleteFileW(ownerPath.c_str());
            }
        }
        CloseHandle(folder);
        if (removed) RemoveDirectoryW(directory.c_str());
    } while (FindNextFileW(search, &entry));
}

std::unique_ptr<UpdateInstaller> UpdateInstaller::download(std::wstring_view url, std::wstring_view version,
                                                          std::wstring_view publisher, std::atomic<int>* progress)
{
    if (publisher.size() != 64) return {};
    const auto folder = temporary_directory();
    GUID id{};
    wchar_t suffix[40]{};
    if (folder.empty() || FAILED(CoCreateGuid(&id)) || !StringFromGUID2(id, suffix, ARRAYSIZE(suffix))) return {};
    auto result = std::make_unique<UpdateInstaller>();
    const std::wstring directory = folder + stagingPrefix + suffix;
    if (!CreateDirectoryW(directory.c_str(), nullptr)) return {};
    result->directory_ = directory;
    result->ownerPath_ = directory + ownerName;
    result->owner_ = CreateFileW(result->ownerPath_.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
        FILE_ATTRIBUTE_NORMAL, nullptr);
    if (result->owner_ == INVALID_HANDLE_VALUE) return {};
    result->path_ = result->directory_ + installerName;
    if (!download_update(url, result->path_.c_str(), progress)) return {};
    if (progress) progress->store(update_verifying, std::memory_order_relaxed);
    result->file_ = CreateFileW(result->path_.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
        FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    FILE_ATTRIBUTE_TAG_INFO attributes{};
    if (result->file_ == INVALID_HANDLE_VALUE ||
        !GetFileInformationByHandleEx(result->file_, FileAttributeTagInfo, &attributes, sizeof(attributes)) ||
        (attributes.FileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) ||
        !verify_update_installer(result->path_.c_str(), result->file_, version, publisher)) return {};
    return result;
}

bool UpdateInstaller::launch(HWND parent, std::unique_ptr<UpdateInstaller> installer, DWORD* failure)
{
    if (failure) *failure = ERROR_SUCCESS;
    if (!installer) {
        if (failure) *failure = ERROR_INVALID_PARAMETER;
        return false;
    }
    SHELLEXECUTEINFOW shell{sizeof(shell)};
    shell.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC | SEE_MASK_FLAG_NO_UI;
    shell.hwnd = parent;
    shell.lpVerb = L"open";
    shell.lpFile = installer->path_.c_str();
    shell.lpDirectory = installer->directory_.c_str();
    shell.nShow = SW_SHOWNORMAL;
    if (!ShellExecuteExW(&shell)) {
        if (failure) *failure = GetLastError();
        return false;
    }
    if (shell.hProcess) {
        try {
            std::thread([process = shell.hProcess, package = std::move(installer)] {
                WaitForSingleObject(process, INFINITE);
                CloseHandle(process);
            }).detach();
        } catch (...) {
            CloseHandle(shell.hProcess);
        }
    }
    return true;
}

} // namespace free_magic
