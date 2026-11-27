#include "update_install.h"

#include <iostream>

int wmain(int argc, wchar_t* argv[])
{
    if (argc == 2 && std::wstring_view(argv[1]) == L"cleanup") {
        free_magic::UpdateInstaller::cleanupAbandoned();
        return 0;
    }
    if (argc != 5) {
        std::wcerr << L"Usage: update_test verify|download|launch <file-or-url> <version> <publisher-sha256>\n";
        return 2;
    }
    const std::wstring_view mode = argv[1];
    bool accepted = false;
    if (mode == L"verify") {
        const HANDLE handle = CreateFileW(argv[2], GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
        accepted = free_magic::verify_update_installer(argv[2], handle, argv[3], argv[4]);
        if (handle != INVALID_HANDLE_VALUE) CloseHandle(handle);
    } else if (mode == L"download" || mode == L"launch") {
        auto installer = free_magic::UpdateInstaller::download(argv[2], argv[3], argv[4]);
        accepted = mode == L"launch" ? free_magic::UpdateInstaller::launch(nullptr, std::move(installer)) : installer != nullptr;
    } else return 2;
    std::wcout << (accepted ? L"ACCEPT" : L"REJECT") << L'\n';
    return accepted ? 0 : 1;
}
