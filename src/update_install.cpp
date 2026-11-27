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
    if (!path_.empty()) DeleteFileW(path_.c_str());
    if (!directory_.empty()) RemoveDirectoryW(directory_.c_str());
}

std::unique_ptr<UpdateInstaller> UpdateInstaller::download(std::wstring_view url, std::wstring_view version,
                                                          std::wstring_view publisher)
{
    if (publisher.size() != 64) return {};
    wchar_t folder[MAX_PATH]{};
    const auto length = GetTempPathW(ARRAYSIZE(folder), folder);
    GUID id{};
    wchar_t suffix[40]{};
    if (!length || length >= ARRAYSIZE(folder) || FAILED(CoCreateGuid(&id)) || !StringFromGUID2(id, suffix, ARRAYSIZE(suffix))) return {};
    auto result = std::make_unique<UpdateInstaller>();
    const std::wstring directory = std::wstring(folder) + L"FreeMagic-" + suffix;
    if (!CreateDirectoryW(directory.c_str(), nullptr)) return {};
    result->directory_ = directory;
    result->path_ = result->directory_ + L"\\FreeMagicSetup.exe";
    if (!download_update(url, result->path_.c_str())) return {};
    result->file_ = CreateFileW(result->path_.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
        FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    FILE_ATTRIBUTE_TAG_INFO attributes{};
    if (result->file_ == INVALID_HANDLE_VALUE ||
        !GetFileInformationByHandleEx(result->file_, FileAttributeTagInfo, &attributes, sizeof(attributes)) ||
        (attributes.FileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) ||
        !verify_update_installer(result->path_.c_str(), result->file_, version, publisher)) return {};
    return result;
}

bool UpdateInstaller::launch(HWND parent, std::unique_ptr<UpdateInstaller> installer)
{
    if (!installer) return false;
    SHELLEXECUTEINFOW shell{sizeof(shell)};
    shell.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC | SEE_MASK_FLAG_NO_UI;
    shell.hwnd = parent;
    shell.lpVerb = L"open";
    shell.lpFile = installer->path_.c_str();
    shell.lpDirectory = installer->directory_.c_str();
    shell.nShow = SW_SHOWNORMAL;
    if (!ShellExecuteExW(&shell)) return false;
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
