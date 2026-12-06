#pragma once

#include <cstdint>
#include <string>
#include <vector>

// The port's own hotkeys, beside the game's controls: open the Settings window over the game (F1, or View +
// Start on a controller), save a state (F5, View + RB) and load it (F9, View + LB). Each can be changed in the
// Settings window's States tab (keyboard keys and controller buttons, each held for 5 seconds to set).
//   Keyboard: Config.toml [keyboard] open_menu / save_state / load_state, SDL key names joined by '+' ("F5",
//   "Left Ctrl+S"), "None" for none; absent, F1 / F5 / F9. A key the game plays (Keybinds) can't be one.
//   Controller: pad_combos.h (chords of 2 or 3 buttons, the first held first, kept from the game).
// Save and load do nothing in LAN play, and while another of the port's menus is up.
namespace PortHotkeys {

enum Hotkey : int { kMenu = 0, kSaveState = 1, kLoadState = 2, kCount = 3 };

const char* Name(int hotkey);  // "Settings", "Save State", "Load State"
// "F5", "Left Ctrl + S", or "None".
std::string KeyLabel(int hotkey);
// "View + RB", named for the controller in use (Xbox, PlayStation, Nintendo), or "None".
std::string PadLabel(int hotkey);
// Controller buttons (aurora's native encoding) named the same way: "View + X".
std::string ButtonsLabel(const std::vector<uint32_t>& buttons);
// How the hotkey is pressed, for messages: "F5 or View + RB", or "" with nothing bound.
std::string HowToPress(int hotkey);

// Whether `scancode` is part of a hotkey's keys (F9's Bluetooth sync gives way to Load State).
bool KeyIsHotkey(int scancode);
// Each presented frame (settings_overlay::Draw): the controller chords completed since the last frame.
void Poll();

// The States tab's capture of a hotkey's keys: keys held as it starts are left out until let go; from the
// first key held, those still held 5 seconds later (1 to 3) are the hotkey's (any change starts the count
// again). Escape keeps the old keys, Delete or Backspace (before any other key) leaves none, 10 s with
// nothing held gives up.
void BeginKeyCapture(int hotkey);
bool KeyCapturing();
void CancelKeyCapture();
struct KeyCaptureStatus {
    std::string held;     // the keys held so far, "Left Ctrl + S"
    int secondsLeft = 0;  // of the 5
    std::string refusal;  // why the keys held can't be the hotkey's
};
enum class KeyCaptureResult { Running, Set, Cleared, Cancelled, Refused };
KeyCaptureResult PollKeyCapture(KeyCaptureStatus& status);
// Keyboard and controller back to F1 / F5 / F9 and View + Start / RB / LB.
void ResetDefaults();

} // namespace PortHotkeys
