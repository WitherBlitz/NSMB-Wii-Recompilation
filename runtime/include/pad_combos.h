#pragma once

#include <cstdint>
#include <string>
#include <vector>

struct PADStatus;

// NSMBW: combination bindings on controllers: 2 or 3 of a controller's buttons or axis directions held
// together for one of the keyboard's actions (Keybinds::Action), the rules in combo_engine.h. Saved
// as Config.toml [controller] "<action>_combos" lists of the [controller] button names
// ("shake_combos = [[\"left_shoulder\", \"right_shoulder\"]]"), shared by every port like the rest of
// [controller]. Decided on this device before the remote's input is sampled, so LAN peers see the
// result as plain remote buttons.
namespace PadCombos {

// After PADRead (virtual_remote.cpp): takes the members' own buttons out of `pads` while they are
// taken by a combination or waiting for one, and works out each port's combination actions.
void Apply(PADStatus* pads);
// The actions (1 << Keybinds::Action) held through combinations on `port` at the last Apply.
uint32_t Actions(uint32_t port);
// "LB / L1 + RB / R1", the action's combinations, or "".
std::string Label(int action);
// The members (native buttons, aurora's PAD encoding) of the action's first combination, or none.
std::vector<uint32_t> FirstMembers(int action);
void Clear(int action);

// A capture on `port`'s controller: the buttons pressed together (sticks and triggers pushed past
// half), up to 3, taken when all are let go. Escape on the keyboard cancels, Delete or Backspace
// clears; 10 s with nothing held cancels.
void BeginCapture(int action, uint32_t port);
// The buttons held so far, "LB / L1 + A / Cross", or "".
std::string CaptureLabel();
enum class CaptureResult { Running, Single, Combo, Cleared, Cancelled };
// Running until the capture ends. Single: one button, in `single` (the caller binds it as before);
// Combo: added to the action's combinations; Cleared: the caller clears the single, the action's
// combinations are already gone.
CaptureResult PollCapture(uint32_t& single);
bool Capturing();

// The port's own hotkeys on controllers (port_hotkeys.h): 0 opens the Settings window, 1 saves a state,
// 2 loads it. Each is a chord of 2 or 3 buttons, the first held first (combo_engine.h rule 6: it waits
// 300 ms for the rest, and the others never wait in play), through the same engine as the combinations,
// so the chord's buttons stay out of the game. Config.toml [controller] expr_open_menu / expr_save_state /
// expr_load_state ("back,start" ...; "none"); absent: View + Start, View + RB, View + LB.
constexpr int kHotkeyCount = 3;
std::vector<uint32_t> HotkeyChord(int hotkey);  // the native buttons, the first first; empty: none
std::string ChordLabel(const std::vector<uint32_t>& members);  // "Back / Select / Create + RB / R1"
// The hotkeys whose chord was completed since the last call (1 << hotkey), on any port.
uint32_t TakeHotkeyPresses();
void ResetHotkeyChords();
// A hotkey's capture on `port`'s controller: inputs held as it starts are left out until let go; from the
// first button held, the buttons still held 5 seconds later are the chord (any change starts the count
// again). Escape keeps the old chord, Delete or Backspace leaves none, 10 s with nothing held gives up.
bool BeginHotkeyCapture(int hotkey, uint32_t port);
bool HotkeyCapturing();
void CancelHotkeyCapture();
struct HotkeyCaptureStatus {
    std::string held;     // the buttons held so far
    std::vector<uint32_t> heldButtons;  // the same, as native buttons (port_hotkeys.h names them)
    int secondsLeft = 0;  // of the 5
    std::string refusal;  // Refused: why
    int takenBy = -1;     // Taken: the hotkey that has that chord
};
enum class HotkeyCaptureResult { Running, Set, Cleared, Cancelled, Refused, Taken };
HotkeyCaptureResult PollHotkeyCapture(HotkeyCaptureStatus& status);

} // namespace PadCombos
