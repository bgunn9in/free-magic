#include "key_mapping.h"

#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>

using namespace free_magic;

int main() {
    Settings settings;
    Mapper mapper;
    constexpr Action play_pause{ActionKind::consumer, 0xcd};

    assert(mapper.press(Key::f8, settings) == Action::keyboard(Key::f8));
    assert(!mapper.press(Key::fn, settings));
    assert(mapper.release(Key::f8) == Action::keyboard(Key::f8));
    assert(mapper.press(Key::f8, settings) == play_pause);
    assert(!mapper.release(Key::fn));
    assert(mapper.release(Key::f8) == play_pause);
    settings.fn_lock = true;
    assert(mapper.press(Key::f8, settings) == play_pause);
    assert(mapper.release(Key::f8) == play_pause);
    assert(!mapper.press(Key::fn, settings));
    assert(mapper.press(Key::f8, settings) == Action::keyboard(Key::f8));
    assert(mapper.release(Key::f8) == Action::keyboard(Key::f8));
    assert(!mapper.release(Key::fn));

    settings.fn_lock = false;
    settings.eject = EjectMode::fn;
    settings.set_modifier(Key::fn, Modifier::insert);
    assert(mapper.press(Key::fn, settings) == Action::keyboard(Key::insert));
    assert(!mapper.press(Key::eject, settings));
    assert(mapper.press(Key::left, settings) == Action::keyboard(Key::home));
    assert(!mapper.release(Key::eject));
    assert(mapper.release(Key::left) == Action::keyboard(Key::home));
    assert(mapper.release(Key::fn) == Action::keyboard(Key::insert));

    settings.eject = EjectMode::print_screen;
    assert(mapper.press(Key::eject, settings) == Action::keyboard(Key::print_screen));
    assert(mapper.release(Key::eject) == Action::keyboard(Key::print_screen));
    settings.eject = EjectMode::forward_delete;
    assert(mapper.press(Key::eject, settings) == Action::keyboard(Key::forward_delete));
    assert(mapper.release(Key::eject) == Action::keyboard(Key::forward_delete));
    settings.eject = EjectMode::toggle_fn_lock;
    assert(mapper.press(Key::eject, settings) == Action::application(AppCommand::toggle_fn_lock));
    assert(mapper.release(Key::eject) == Action::application(AppCommand::toggle_fn_lock));
    settings.eject = EjectMode::fn;
    assert(!mapper.press(Key::eject, settings));
    assert(mapper.press(Key::escape, settings) == Action::application(AppCommand::toggle_fn_lock));
    assert(mapper.release(Key::escape) == Action::application(AppCommand::toggle_fn_lock));
    assert(!mapper.release(Key::eject));

    settings.apply_modifier_preset(ModifierPreset::windows);
    assert(mapper.press(Key::right_alt, settings) == Action::keyboard(Key::right_windows));
    settings.set_modifier(Key::right_alt, Modifier::disabled);
    assert(!mapper.press(Key::right_alt, settings));
    assert(mapper.release(Key::right_alt) == Action::keyboard(Key::right_windows));
    assert(!mapper.press(Key::right_alt, settings));
    assert(!mapper.release(Key::right_alt));

    assert(mapper.press(Key::f13, settings) == Action::keyboard(Key::print_screen));
    assert(!mapper.press(Key::print_screen, settings));
    assert(!mapper.release(Key::f13));
    assert(mapper.release(Key::print_screen) == Action::keyboard(Key::print_screen));
    assert(mapper.press(Key::f16, settings) == Action::application(AppCommand::file_explorer));
    assert(mapper.release(Key::f16) == Action::application(AppCommand::file_explorer));
    settings.extended_functions[3] = Action::keyboard(Key::f16);
    assert(mapper.press(Key::f16, settings) == Action::keyboard(Key::f16));
    assert(mapper.release(Key::f16) == Action::keyboard(Key::f16));

    settings.clear = ClearMode::backspace;
    assert(mapper.press(Key::num_lock, settings) == Action::keyboard(Key::backspace));
    assert(mapper.release(Key::num_lock) == Action::keyboard(Key::backspace));
    assert(mapper.press(Key::keypad_equal, settings) == Action::keyboard(Key::equal));
    assert(mapper.release(Key::keypad_equal) == Action::keyboard(Key::equal));

    assert(!mapper.press(Key::fn, settings));
    assert(!mapper.press(Key::eject, settings));
    assert(!mapper.release(Key::fn));
    assert(mapper.press(Key::f8, settings) == play_pause);
    int releases = 0;
    mapper.reset([&](Action action) {
        assert(action == play_pause);
        ++releases;
    });
    assert(releases == 1);
    assert(!mapper.release(Key::f8));
    assert(!mapper.press(static_cast<Key>(0x01), settings));
    assert(!mapper.press(static_cast<Key>(0x102), settings));
    assert(mapper.press(Key::f8, settings) == Action::keyboard(Key::f8));
    assert(mapper.release(Key::f8) == Action::keyboard(Key::f8));
    settings.apply_modifier_preset(ModifierPreset::apple);
    assert(mapper.press(Key::left_alt, settings) == Action::keyboard(Key::left_alt));
    assert(mapper.press(Key::left_windows, settings) == Action::keyboard(Key::left_windows));
    assert(!mapper.press(Key::fn, settings));
    assert(mapper.press(Key::f11, settings) == Action::keyboard(Key::print_screen));
    settings.fn_emoji = true;
    assert(mapper.press(Key::e, settings) == Action::application(AppCommand::emoji_picker));
}
