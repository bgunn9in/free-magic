#include "session_mapping.h"

#include <algorithm>

namespace free_magic {
namespace {

struct Binding {
    WORD vk;
    Key key;
};

constexpr Binding keys[]{
    {VK_LCONTROL, Key::left_control}, {VK_RCONTROL, Key::right_control},
    {VK_LSHIFT, Key::left_shift}, {VK_RSHIFT, Key::right_shift},
    {VK_LMENU, Key::left_alt}, {VK_RMENU, Key::right_alt},
    {VK_LWIN, Key::left_windows}, {VK_RWIN, Key::right_windows},
    {VK_CAPITAL, Key::caps_lock}, {VK_APPS, Key::menu},
    {VK_INSERT, Key::insert}, {VK_DELETE, Key::forward_delete},
    {VK_BACK, Key::backspace}, {VK_CLEAR, Key::clear}, {VK_NUMLOCK, Key::num_lock},
    {VK_SNAPSHOT, Key::print_screen}, {VK_SCROLL, Key::scroll_lock}, {VK_PAUSE, Key::pause},
};

Key source_key(DWORD vk)
{
    if (vk >= VK_F1 && vk <= VK_F12) return static_cast<Key>(static_cast<unsigned>(Key::f1) + vk - VK_F1);
    if (vk >= VK_F13 && vk <= VK_F19) return static_cast<Key>(static_cast<unsigned>(Key::f13) + vk - VK_F13);
    for (const auto& binding : keys) if (binding.vk == vk) return binding.key;
    return {};
}

WORD target_vk(Action action)
{
    if (action.kind != ActionKind::keyboard) return 0;
    const auto key = static_cast<Key>(action.code);
    if (key >= Key::f1 && key <= Key::f12) return VK_F1 + action.code - static_cast<unsigned>(Key::f1);
    if (key >= Key::f13 && key <= Key::f19) return VK_F13 + action.code - static_cast<unsigned>(Key::f13);
    for (const auto& binding : keys) if (binding.key == key) return binding.vk;
    return 0;
}

bool inject(WORD key, bool up)
{
    INPUT input{};
    input.type = INPUT_KEYBOARD;
    input.ki.wVk = key;
    const auto scan = MapVirtualKeyW(key, MAPVK_VK_TO_VSC_EX);
    input.ki.dwFlags = (up ? KEYEVENTF_KEYUP : 0) | ((scan >> 8) == 0xe0 ? KEYEVENTF_EXTENDEDKEY : 0);
    return SendInput(1, &input, sizeof(input)) == 1;
}

} // namespace

SessionMapping* SessionMapping::current_ = nullptr;

SessionMapping::~SessionMapping() { stop(); }

bool SessionMapping::start(HWND owner)
{
    if (hook_) return true;
    owner_ = owner;
    hook_ = SetWindowsHookExW(WH_KEYBOARD_LL, callback, GetModuleHandleW(nullptr), 0);
    if (hook_) current_ = this;
    return active();
}

void SessionMapping::stop()
{
    if (!hook_) return;
    UnhookWindowsHookEx(hook_);
    hook_ = nullptr;
    current_ = nullptr;
    release_held();
}

void SessionMapping::release_held()
{
    for (auto& held : held_) {
        const WORD vk = held.consumed ? target_vk(held.action) : 0;
        held = {};
        if (vk && std::ranges::none_of(held_, [&](const Held& other) { return target_vk(other.action) == vk; })) {
            inject(vk, true);
        }
    }
}

LRESULT CALLBACK SessionMapping::callback(int code, WPARAM message, LPARAM data)
{
    if (code == HC_ACTION && current_ && current_->handle(*reinterpret_cast<const KBDLLHOOKSTRUCT*>(data))) return 1;
    return CallNextHookEx(nullptr, code, message, data);
}

bool SessionMapping::handle(const KBDLLHOOKSTRUCT& input)
{
    if ((input.flags & LLKHF_INJECTED) || input.vkCode >= held_.size()) return false;
    const Key key = source_key(input.vkCode);
    if (key == Key{}) return false;
    auto& held = held_[input.vkCode];
    if (input.flags & LLKHF_UP) {
        if (!held.down) return false;
        const Held previous = held;
        held = {};
        const auto vk = target_vk(previous.action);
        if (!vk) return previous.consumed;
        const bool another = std::ranges::any_of(held_, [&](const Held& other) { return target_vk(other.action) == vk; });
        if (previous.consumed && !another) inject(vk, true);
        return previous.consumed || another;
    }
    if (held.down) {
        const auto vk = target_vk(held.action);
        if (held.consumed && vk && vk != input.vkCode && key < Key::left_control) inject(vk, false);
        return held.consumed;
    }

    Mapper mapper;
    const auto native = Action::keyboard(key);
    const auto action = settings_.modifier_for(key) == Modifier::fn ? native : mapper.press(key, settings_);
    held = {action, true, true};
    const auto vk = target_vk(action);
    if (vk) {
        const bool another = std::ranges::any_of(held_, [&](const Held& other) {
            return &other != &held && target_vk(other.action) == vk;
        });
        if (another) return true;
        if (vk != input.vkCode && inject(vk, false)) return true;
    } else if (!action || PostMessageW(owner_, sessionActionMessage, static_cast<WPARAM>(action.kind), action.code)) {
        return true;
    }
    held = {native, true, false};
    return false;
}

} // namespace free_magic
