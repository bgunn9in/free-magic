#pragma once

#include "key_mapping.h"

#include <windows.h>
#include <array>

namespace free_magic {

inline constexpr UINT sessionActionMessage = WM_APP + 40;

class SessionMapping {
public:
    ~SessionMapping();
    bool start(HWND owner);
    void stop();
    void release_held();
    void settings(const Settings& settings) { settings_ = settings; }
    bool active() const { return hook_ != nullptr; }

private:
    static LRESULT CALLBACK callback(int code, WPARAM message, LPARAM data);
    bool handle(const KBDLLHOOKSTRUCT& input);

    struct Held {
        Action action{};
        bool down = false;
        bool consumed = false;
    };

    HHOOK hook_ = nullptr;
    HWND owner_ = nullptr;
    Settings settings_{};
    std::array<Held, 256> held_{};
    static SessionMapping* current_;
};

} // namespace free_magic
