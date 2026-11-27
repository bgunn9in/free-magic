#include "key_mapping.h"

namespace free_magic {
namespace {

constexpr size_t index_of(Key key) {
    return static_cast<size_t>(key);
}

constexpr int modifier_index(Key key) {
    if (key >= Key::left_control && key <= Key::right_windows) {
        return static_cast<int>(key) - static_cast<int>(Key::left_control);
    }
    if (key == Key::caps_lock) {
        return 8;
    }
    return key == Key::fn ? 9 : -1;
}

constexpr Action consumer(unsigned short usage) {
    return {ActionKind::consumer, usage};
}

constexpr Action fn_row[] = {
    consumer(0x70),  // Display brightness decrement
    consumer(0x6f),  // Display brightness increment
    Action::application(AppCommand::task_view),
    Action::application(AppCommand::app_switcher),
    Action::keyboard(Key::f5),
    Action::keyboard(Key::f6),
    consumer(0xb6),  // Previous track
    consumer(0xcd),  // Play/pause
    consumer(0xb5),  // Next track
    consumer(0xe2),  // Mute
    consumer(0xea),  // Volume decrement
    consumer(0xe9),  // Volume increment
};

constexpr Action shifted_media[] = {
    consumer(0xb4),  // Rewind
    consumer(0xb7),  // Stop
    consumer(0xb3),  // Fast forward
};

}  // namespace

void Settings::set_modifier(Key key, Modifier modifier) {
    if (const int index = modifier_index(key); index >= 0) {
        modifiers_[index] = modifier;
    }
}

Modifier Settings::modifier_for(Key key) const {
    constexpr Modifier native[] = {Modifier::control, Modifier::shift, Modifier::alt, Modifier::windows,
        Modifier::control, Modifier::shift, Modifier::alt, Modifier::windows, Modifier::caps_lock, Modifier::fn};
    const int index = modifier_index(key);
    if (index < 0) {
        return Modifier::unchanged;
    }
    return modifiers_[index] == Modifier::unchanged ? native[index] : modifiers_[index];
}

void Settings::apply_modifier_preset(ModifierPreset preset) {
    for (auto& modifier : modifiers_) {
        modifier = Modifier::unchanged;
    }
    if (preset == ModifierPreset::windows) {
        set_modifier(Key::left_alt, Modifier::windows);
        set_modifier(Key::right_alt, Modifier::windows);
        set_modifier(Key::left_windows, Modifier::alt);
        set_modifier(Key::right_windows, Modifier::alt);
    }
    if (preset == ModifierPreset::macos) {
        set_modifier(Key::left_control, Modifier::windows);
        set_modifier(Key::right_control, Modifier::windows);
        set_modifier(Key::left_windows, Modifier::control);
        set_modifier(Key::right_windows, Modifier::control);
    }
}

bool Mapper::active(Action action) const {
    for (const auto& key : held_) {
        if (key.down && key.action == action) {
            return true;
        }
    }
    return false;
}

Action Mapper::press(Key key, const Settings& settings) {
    const auto index = index_of(key);
    if (index < 4 || index >= keyCount || held_[index].down) {
        return {};
    }

    Held resolved = resolve(key, settings);
    const bool already_active = resolved.action && active(resolved.action);
    fn_emoji_pending_ = key == Key::fn && resolved.fn && settings.fn_emoji;
    if (fn_emoji_pending_) {
        for (const auto& held : held_) {
            if (held.down) {
                fn_emoji_pending_ = false;
                break;
            }
        }
    }
    resolved.down = true;
    held_[index] = resolved;
    if (resolved.fn) {
        ++fn_count_;
    }
    return already_active ? Action{} : resolved.action;
}

Action Mapper::release(Key key, Action* tap) {
    const auto index = index_of(key);
    if (index >= keyCount || !held_[index].down) {
        return {};
    }

    const Held previous = held_[index];
    held_[index] = {};
    if (key == Key::fn && fn_emoji_pending_) {
        if (tap) *tap = Action::application(AppCommand::emoji_picker);
        fn_emoji_pending_ = false;
    }
    if (previous.fn) {
        --fn_count_;
    }
    if (previous.action && !active(previous.action)) {
        return previous.action;
    }
    return {};
}

Mapper::Held Mapper::resolve(Key key, const Settings& settings) const {
    if (key == Key::eject) {
        switch (settings.eject) {
        case EjectMode::lock_workstation: return {Action::application(AppCommand::lock_workstation)};
        case EjectMode::fn: return {.fn = true};
        case EjectMode::disabled: return {};
        case EjectMode::print_screen: return {Action::keyboard(Key::print_screen)};
        case EjectMode::toggle_fn_lock: return {Action::application(AppCommand::toggle_fn_lock)};
        case EjectMode::forward_delete: return {Action::keyboard(Key::forward_delete)};
        }
        return {};
    }

    if (modifier_index(key) >= 0) {
        const auto sided = [key](Key logical) {
            const auto offset = key >= Key::right_control && key <= Key::right_windows ? 4 : 0;
            return Action::keyboard(static_cast<Key>(index_of(logical) + offset));
        };
        switch (settings.modifier_for(key)) {
        case Modifier::unchanged: break;
        case Modifier::control: return {sided(Key::left_control)};
        case Modifier::shift: return {sided(Key::left_shift)};
        case Modifier::alt: return {sided(Key::left_alt)};
        case Modifier::windows: return {sided(Key::left_windows)};
        case Modifier::caps_lock: return {Action::keyboard(Key::caps_lock)};
        case Modifier::fn: return {.fn = true};
        case Modifier::menu: return {Action::keyboard(Key::menu)};
        case Modifier::copilot: return {Action::application(AppCommand::copilot)};
        case Modifier::disabled: return {};
        case Modifier::insert: return {Action::keyboard(Key::insert)};
        }
        return key == Key::fn ? Held{.fn = true} : Held{Action::keyboard(key)};
    }

    if (key == Key::num_lock || key == Key::clear) {
        switch (settings.clear) {
        case ClearMode::num_lock: return {Action::keyboard(Key::num_lock)};
        case ClearMode::forward_delete: return {Action::keyboard(Key::forward_delete)};
        case ClearMode::backspace: return {Action::keyboard(Key::backspace)};
        case ClearMode::disabled: return {};
        }
        return {};
    }
    if (settings.fix_keypad_equal && isKeypadEqual(key)) {
        return {Action::keyboard(Key::equal)};
    }
    if (settings.swap_iso && (key == Key::grave || key == Key::non_us_backslash)) {
        return {Action::keyboard(key == Key::grave ? Key::non_us_backslash : Key::grave)};
    }

    if (fn_count_ != 0) {
        switch (key) {
        case Key::left: return {Action::keyboard(Key::home)};
        case Key::right: return {Action::keyboard(Key::end)};
        case Key::up: return {Action::keyboard(Key::page_up)};
        case Key::down: return {Action::keyboard(Key::page_down)};
        case Key::backspace: return {Action::keyboard(Key::forward_delete)};
        case Key::enter: return {Action::keyboard(Key::insert)};
        case Key::escape:
            return {settings.fn_esc_pause ? Action::keyboard(Key::pause) : Action::application(AppCommand::toggle_fn_lock)};
        case Key::e:
            if (settings.fn_emoji) {
                return {Action::application(AppCommand::emoji_picker)};
            }
            break;
        case Key::p: return {Action::keyboard(Key::print_screen)};
        case Key::space:
            if (settings.fn_space_sleeps) {
                return {{ActionKind::system, 0x82}};  // Generic Desktop System Sleep
            }
            break;
        case Key::f11:
            if (active(Action::keyboard(Key::left_alt)) && active(Action::keyboard(Key::left_windows))) {
                return {Action::keyboard(Key::print_screen)};
            }
            [[fallthrough]];
        case Key::f12:
            if (active(Action::keyboard(Key::left_shift))) {
                return {Action::keyboard(key == Key::f11 ? Key::print_screen : Key::scroll_lock)};
            }
            break;
        default: break;
        }
    }

    if (key >= Key::f1 && key <= Key::f12 && settings.fn_lock != (fn_count_ != 0)) {
        if (key >= Key::f7 && key <= Key::f9 &&
            (active(Action::keyboard(Key::left_shift)) || active(Action::keyboard(Key::right_shift)))) {
            return {shifted_media[index_of(key) - index_of(Key::f7)]};
        }
        return {fn_row[index_of(key) - index_of(Key::f1)]};
    }
    if (key >= Key::f13 && key <= Key::f19) {
        return {settings.extended_functions[index_of(key) - index_of(Key::f13)]};
    }
    return {Action::keyboard(key)};
}

}  // namespace free_magic
