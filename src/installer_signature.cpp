#include "update_install.h"

#include <wincrypt.h>
#include <wintrust.h>
#include <softpub.h>

#include <array>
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
    const auto status = WinVerifyTrust(noInteractiveWindow, &action, &trust);
    // The pinned project certificate can authenticate the user-mode installer
    // without adding it to a Windows trust store.
    if (status == ERROR_SUCCESS || status == CERT_E_UNTRUSTEDROOT) {
        const auto provider = WTHelperProvDataFromStateData(trust.hWVTStateData);
        const auto signer = provider ? WTHelperGetProvSignerFromChain(provider, 0, FALSE, 0) : nullptr;
        const auto certificate = signer ? WTHelperGetProvCertFromChain(signer, 0) : nullptr;
        valid = certificate && publisher_matches(certificate->pCert, publisher);
    }
    trust.dwStateAction = WTD_STATEACTION_CLOSE;
    WinVerifyTrust(noInteractiveWindow, &action, &trust);
    return valid && (version.empty() || version_matches(path, version));
}

} // namespace free_magic
