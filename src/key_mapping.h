#pragma once

#include "key_usage.h"

#include <stddef.h>

namespace free_magic {

enum class ActionKind : unsigned char { none, keyboard, consumer, system, application };

enum class AppCommand : unsigned short {
    task_view, app_switcher, lock_workstation, copilot,
    file_explorer, calculator, notepad, task_manager, toggle_fn_lock, emoji_picker,
};

struct Action {
    ActionKind kind = ActionKind::none;
    unsigned short code = 0;

    constexpr explicit operator bool() const { return kind != ActionKind::none; }
    constexpr bool operator==(const Action&) const = default;

    static constexpr Action keyboard(Key key) {
        return {ActionKind::keyboard, static_cast<unsigned short>(key)};
    }

    static constexpr Action application(AppCommand command) {
        return {ActionKind::application, static_cast<unsigned short>(command)};
    }
};

enum class Modifier : unsigned char {
    unchanged, control, shift, alt, windows, caps_lock, fn, menu, copilot, disabled, insert,
};

enum class ModifierPreset : unsigned char { apple, windows, macos };
enum class EjectMode : unsigned char { lock_workstation, fn, disabled, print_screen, toggle_fn_lock, forward_delete };
enum class ClearMode : unsigned char { num_lock, forward_delete, backspace, disabled };
inline constexpr size_t keyCount = static_cast<size_t>(Key::eject) + 1;
inline constexpr size_t extendedFunctionCount = 7;
inline constexpr Key modifiableKeys[] = {Key::left_control, Key::left_shift, Key::left_alt, Key::left_windows,
    Key::right_control, Key::right_shift, Key::right_alt, Key::right_windows, Key::caps_lock, Key::fn};
inline constexpr size_t modifiableKeyCount = sizeof(modifiableKeys) / sizeof(Key);

struct Settings {
    void set_modifier(Key key, Modifier modifier);
    Modifier modifier_for(Key key) const;
    void apply_modifier_preset(ModifierPreset preset);

    bool fn_lock = false;
    bool fn_space_sleeps = true;
    bool fix_keypad_equal = true;
    bool swap_iso = false;
    bool fn_esc_pause = false;
    bool fn_emoji = false;
    EjectMode eject = EjectMode::lock_workstation;
    ClearMode clear = ClearMode::num_lock;
    Action extended_functions[extendedFunctionCount] = {
        Action::keyboard(standardExtendedKey(Key::f13)), Action::keyboard(standardExtendedKey(Key::f14)),
        Action::keyboard(standardExtendedKey(Key::f15)), Action::application(AppCommand::file_explorer),
        Action::application(AppCommand::calculator), Action::application(AppCommand::notepad),
        Action::application(AppCommand::task_manager),
    };

private:
    Modifier modifiers_[modifiableKeyCount]{};
};

class Mapper {
public:
    Action press(Key key, const Settings& settings);
    Action release(Key key, Action* tap = nullptr);

    template <typename Emit>
    void reset(Emit&& emit_release) {
        for (size_t index = 0; index < keyCount; ++index) {
            if (Action action = release(static_cast<Key>(index))) {
                emit_release(action);
            }
        }
    }

private:
    struct Held {
        Action action{};
        bool down = false;
        bool fn = false;
    };

    Held resolve(Key key, const Settings& settings) const;
    bool active(Action action) const;

    Held held_[keyCount]{};
    size_t fn_count_ = 0;
    bool fn_emoji_pending_ = false;
};

}  // namespace free_magic
