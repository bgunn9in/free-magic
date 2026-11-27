#pragma once

#include "key_mapping.h"

namespace free_magic {

inline constexpr unsigned char profileVersion = 4;
inline constexpr unsigned firstProfileSize = 7;
inline constexpr unsigned char allExtendedActions = 0x7f;
inline constexpr unsigned char inheritPreset = 0xff;
inline constexpr unsigned overridesOffset = 9;
inline constexpr size_t profileSize = overridesOffset + modifiableKeyCount + 1;
struct ProfileBytes {
    unsigned char bytes[profileSize];

    bool operator==(const ProfileBytes&) const = default;
};

struct Profile {
    Settings settings;
    ModifierPreset preset = ModifierPreset::apple;
    bool fnInsert = false;
    unsigned char extendedActions = allExtendedActions;
    unsigned char overrides[modifiableKeyCount] = {inheritPreset, inheritPreset, inheritPreset, inheritPreset, inheritPreset,
        inheritPreset, inheritPreset, inheritPreset, inheritPreset, inheritPreset};

    void apply_modifiers() {
        settings.apply_modifier_preset(preset);
        if (fnInsert) {
            settings.set_modifier(Key::fn, Modifier::insert);
        }
        for (size_t index = 0; index < modifiableKeyCount; ++index) {
            if (overrides[index] != inheritPreset) {
                settings.set_modifier(modifiableKeys[index], static_cast<Modifier>(overrides[index]));
            }
        }
    }

    void select_preset(ModifierPreset selected) {
        preset = selected;
        for (size_t index = 0; index < modifiableKeyCount; ++index) {
            const auto key = modifiableKeys[index];
            if (key == Key::left_control || key == Key::right_control || key == Key::left_alt ||
                key == Key::right_alt || key == Key::left_windows || key == Key::right_windows) {
                overrides[index] = inheritPreset;
            }
        }
        apply_modifiers();
    }

    void swap_modifier_roles(Modifier first, Modifier second) {
        apply_modifiers();
        for (size_t index = 0; index < modifiableKeyCount; ++index) {
            const auto role = settings.modifier_for(modifiableKeys[index]);
            if (role == first || role == second) {
                overrides[index] = static_cast<unsigned char>(role == first ? second : first);
            }
        }
        apply_modifiers();
    }

    ProfileBytes encode() const {
        ProfileBytes result{{profileVersion, settings.fn_lock, static_cast<unsigned char>(settings.eject),
                static_cast<unsigned char>(settings.clear), settings.fix_keypad_equal, settings.fn_space_sleeps,
                static_cast<unsigned char>(preset), fnInsert, extendedActions}};
        for (size_t index = 0; index < modifiableKeyCount; ++index) {
            result.bytes[overridesOffset + index] = overrides[index];
        }
        result.bytes[profileSize - 1] = (settings.swap_iso ? 1 : 0) |
            (settings.fn_esc_pause ? 2 : 0) | (settings.fn_emoji ? 4 : 0);
        return result;
    }

    bool decode(const unsigned char* bytes, size_t size) {
        if (!bytes || size < firstProfileSize || bytes[0] < 1 || bytes[0] > profileVersion ||
            size != (bytes[0] == profileVersion ? profileSize : firstProfileSize + bytes[0] - 1)) {
            return false;
        }
        const unsigned char version = bytes[0];
        const auto fn = version >= 2 ? bytes[7] : 0;
        const auto actions = version >= 3 ? bytes[8] : allExtendedActions;
        const unsigned char flags = version >= 4 ? bytes[profileSize - 1] : 0;
        const EjectMode lastEject = version == 1 ? EjectMode::disabled :
            version < 4 ? EjectMode::toggle_fn_lock : EjectMode::forward_delete;
        if (bytes[1] > 1 || bytes[4] > 1 || bytes[5] > 1 || fn > 1 || actions > allExtendedActions ||
            flags > 7 ||
            bytes[2] > static_cast<unsigned>(lastEject) ||
            bytes[3] > static_cast<unsigned>(ClearMode::disabled) ||
            bytes[6] > static_cast<unsigned>(ModifierPreset::macos)) {
            return false;
        }
        if (version >= 4) {
            for (size_t index = 0; index < modifiableKeyCount; ++index) {
                const auto modifier = bytes[overridesOffset + index];
                if (modifier != inheritPreset && modifier > static_cast<unsigned>(Modifier::insert)) {
                    return false;
                }
            }
        }
        settings = {};
        settings.fn_lock = bytes[1] != 0;
        settings.eject = static_cast<EjectMode>(bytes[2]);
        settings.clear = static_cast<ClearMode>(bytes[3]);
        settings.fix_keypad_equal = bytes[4] != 0;
        settings.fn_space_sleeps = bytes[5] != 0;
        settings.swap_iso = (flags & 1) != 0;
        settings.fn_esc_pause = (flags & 2) != 0;
        settings.fn_emoji = (flags & 4) != 0;
        preset = static_cast<ModifierPreset>(bytes[6]);
        fnInsert = fn != 0;
        extendedActions = actions;
        for (size_t index = 0; index < modifiableKeyCount; ++index) {
            overrides[index] = version >= 4 ? bytes[overridesOffset + index] : inheritPreset;
        }
        apply_modifiers();
        for (size_t index = 0; index < extendedFunctionCount; ++index) {
            if (!(extendedActions & (1U << index))) {
                settings.extended_functions[index] =
                    Action::keyboard(static_cast<Key>(static_cast<size_t>(Key::f13) + index));
            }
        }
        return true;
    }
};

} // namespace free_magic
