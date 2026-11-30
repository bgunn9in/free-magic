#pragma once

#include <windows.h>

#include <atomic>
#include <memory>
#include <string>
#include <string_view>

namespace free_magic {

bool verify_update_installer(const wchar_t* path, HANDLE file, std::wstring_view version, std::wstring_view publisher);

class UpdateInstaller {
public:
    UpdateInstaller() = default;
    UpdateInstaller(const UpdateInstaller&) = delete;
    UpdateInstaller& operator=(const UpdateInstaller&) = delete;
    ~UpdateInstaller();

    static std::unique_ptr<UpdateInstaller> download(std::wstring_view url, std::wstring_view version,
                                                      std::wstring_view publisher, std::atomic<int>* progress = nullptr);
    static bool launch(HWND parent, std::unique_ptr<UpdateInstaller> installer, DWORD* failure = nullptr);
    static void cleanupAbandoned();

private:
    std::wstring directory_;
    std::wstring path_;
    std::wstring ownerPath_;
    HANDLE owner_ = INVALID_HANDLE_VALUE;
    HANDLE file_ = INVALID_HANDLE_VALUE;
};

} // namespace free_magic
