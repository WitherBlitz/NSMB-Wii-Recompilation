// port_hotkeys.cpp - see port_hotkeys.h.
#include "port_hotkeys.h"

#include "keybinds.h"
#include "netplay_ui.h"
#include "pad_combos.h"
#include "runtime_config.h"
#include "runtime_log.h"
#include "standalone_save_state.h"

#include <aurora/sdl_gamepad.h>
#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_timer.h>
#include <dolphin/pad.h>

#include <algorithm>
#include <array>
#include <mutex>
#include <vector>

namespace PortHotkeys {
namespace {

constexpr const char* kNames[kCount] = {"Settings", "Save State", "Load State"};
constexpr const char* kConfigKeys[kCount] = {"open_menu", "save_state", "load_state"};
constexpr SDL_Scancode kDefaults[kCount] = {SDL_SCANCODE_F1, SDL_SCANCODE_F5, SDL_SCANCODE_F9};
constexpr size_t kMaxKeys = 3;
constexpr uint64_t kHoldNs = 5'000'000'000, kIdleNs = 10'000'000'000;

std::mutex g_mutex;
bool g_loaded = false;
std::array<std::vector<int>, kCount> g_keys;  // scancodes, in the order they were pressed
std::array<bool, kCount> g_keysHeld{};        // all of a hotkey's keys held at the last Poll

std::string KeyName(int code) {
    const char* name = SDL_GetScancodeName(static_cast<SDL_Scancode>(code));
    return name != nullptr && *name != '\0' ? name : "?";
}

std::string KeysLabel(const std::vector<int>& keys) {
    std::string text;
    for (const int code : keys) text += (text.empty() ? "" : " + ") + KeyName(code);
    return text;
}

void LoadLocked() {
    if (g_loaded) return;
    g_loaded = true;
    for (int hotkey = 0; hotkey < kCount; ++hotkey) {
        const std::string text = RuntimeConfigFile::KeyboardBinding(kConfigKeys[hotkey]);
        g_keys[hotkey].clear();
        if (text.empty()) {
            g_keys[hotkey].push_back(kDefaults[hotkey]);
            continue;
        }
        size_t at = 0;
        while (text != "None" && at <= text.size()) {
            const size_t plus = text.find('+', at);
            const std::string name = text.substr(at, plus == std::string::npos ? std::string::npos : plus - at);
            const SDL_Scancode code = SDL_GetScancodeFromName(name.c_str());
            if (code != SDL_SCANCODE_UNKNOWN && g_keys[hotkey].size() < kMaxKeys &&
                std::find(g_keys[hotkey].begin(), g_keys[hotkey].end(), code) == g_keys[hotkey].end()) {
                g_keys[hotkey].push_back(code);
            }
            if (plus == std::string::npos) break;
            at = plus + 1;
        }
    }
}

void SaveLocked(int hotkey) {
    std::string text;
    for (const int code : g_keys[hotkey]) text += (text.empty() ? "" : "+") + KeyName(code);
    RuntimeConfigFile::SetKeyboardBinding(kConfigKeys[hotkey], text.empty() ? "None" : text);
}

bool KeyDown(int code) {
    int count = 0;
    const bool* keys = SDL_GetKeyboardState(&count);
    return (keys != nullptr && code >= 0 && code < count && keys[code]) || Keybinds::ScriptKeyHeld(code);
}

// A controller button's name as the controller in use labels it.
std::string ButtonName(uint32_t native, SDL_GamepadType type) {
    const bool ps = type == SDL_GAMEPAD_TYPE_PS3 || type == SDL_GAMEPAD_TYPE_PS4 || type == SDL_GAMEPAD_TYPE_PS5;
    const bool nintendo = type == SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO ||
                          type == SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT ||
                          type == SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT ||
                          type == SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR;
    if (PADIsAxisButton(native)) {
        const uint32_t axis = PADAxisButtonAxis(native);
        if (axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER) return ps ? "L2" : nintendo ? "ZL" : "LT";
        if (axis == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) return ps ? "R2" : nintendo ? "ZR" : "RT";
        const bool negative = PADAxisButtonNegative(native);
        const char* stick = axis <= SDL_GAMEPAD_AXIS_LEFTY ? "Left Stick" : "Right Stick";
        const bool horizontal = axis == SDL_GAMEPAD_AXIS_LEFTX || axis == SDL_GAMEPAD_AXIS_RIGHTX;
        return std::string(stick) + (horizontal ? (negative ? " Left" : " Right") : (negative ? " Up" : " Down"));
    }
    switch (native) {
    case SDL_GAMEPAD_BUTTON_BACK: return ps ? (type == SDL_GAMEPAD_TYPE_PS5 ? "Create" : type == SDL_GAMEPAD_TYPE_PS4 ? "Share" : "Select")
                                            : nintendo ? "-" : "View";
    case SDL_GAMEPAD_BUTTON_START: return ps ? (type == SDL_GAMEPAD_TYPE_PS3 ? "Start" : "Options") : nintendo ? "+" : "Menu";
    case SDL_GAMEPAD_BUTTON_GUIDE: return ps ? "PS" : nintendo ? "Home" : "Guide";
    case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: return ps ? "L1" : nintendo ? "L" : "LB";
    case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: return ps ? "R1" : nintendo ? "R" : "RB";
    case SDL_GAMEPAD_BUTTON_LEFT_STICK: return ps ? "L3" : "LS";
    case SDL_GAMEPAD_BUTTON_RIGHT_STICK: return ps ? "R3" : "RS";
    case SDL_GAMEPAD_BUTTON_DPAD_UP: return "D-pad Up";
    case SDL_GAMEPAD_BUTTON_DPAD_DOWN: return "D-pad Down";
    case SDL_GAMEPAD_BUTTON_DPAD_LEFT: return "D-pad Left";
    case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: return "D-pad Right";
    case SDL_GAMEPAD_BUTTON_TOUCHPAD: return "Touchpad";
    case SDL_GAMEPAD_BUTTON_MISC1: return "Share";
    default: break;
    }
    if (native <= SDL_GAMEPAD_BUTTON_NORTH) {
        switch (SDL_GetGamepadButtonLabelForType(type, static_cast<SDL_GamepadButton>(native))) {
        case SDL_GAMEPAD_BUTTON_LABEL_A: return "A";
        case SDL_GAMEPAD_BUTTON_LABEL_B: return "B";
        case SDL_GAMEPAD_BUTTON_LABEL_X: return "X";
        case SDL_GAMEPAD_BUTTON_LABEL_Y: return "Y";
        case SDL_GAMEPAD_BUTTON_LABEL_CROSS: return "Cross";
        case SDL_GAMEPAD_BUTTON_LABEL_CIRCLE: return "Circle";
        case SDL_GAMEPAD_BUTTON_LABEL_SQUARE: return "Square";
        case SDL_GAMEPAD_BUTTON_LABEL_TRIANGLE: return "Triangle";
        default: break;
        }
    }
    return PadCombos::ChordLabel({native});
}

SDL_GamepadType PlayerOneType() {
    const s32 index = PADGetIndexForPort(0);
    SDL_Gamepad* gamepad = index >= 0 ? PADGetSDLGamepadForIndex(static_cast<u32>(index)) : nullptr;
    return gamepad != nullptr ? aurora::sdl::GetGamepadType(gamepad) : SDL_GAMEPAD_TYPE_XBOXONE;
}

void Fire(int hotkey, const char* source) {
    RT_LOGF(RT_TAG_RUNTIME, "[hotkey] %s %s: %s\n", source,
            source[0] == 'k' ? KeyLabel(hotkey).c_str() : PadLabel(hotkey).c_str(), kNames[hotkey]);
    if (hotkey == kMenu) {
        NetplayUi::ToggleSettingsFromPlay();
        return;
    }
    // Not over another of the port's menus (the Settings window's own Save and Load rows do that).
    if (NetplayUi::MenuUp()) return;
    if (hotkey == kSaveState) StandaloneState::RequestSave();
    else StandaloneState::RequestLoad();
}

// The keyboard capture.
struct KeyCapture {
    bool active = false;
    int hotkey = 0;
    std::array<bool, SDL_SCANCODE_COUNT> heldAtStart{};
    std::vector<int> held;  // in the order pressed
    uint64_t heldSinceNs = 0, idleSinceNs = 0;
} g_capture;

}  // namespace

const char* Name(int hotkey) { return hotkey >= 0 && hotkey < kCount ? kNames[hotkey] : "?"; }

std::string KeyLabel(int hotkey) {
    std::lock_guard<std::mutex> lock(g_mutex);
    LoadLocked();
    if (hotkey < 0 || hotkey >= kCount || g_keys[hotkey].empty()) return "None";
    return KeysLabel(g_keys[hotkey]);
}

std::string ButtonsLabel(const std::vector<uint32_t>& buttons) {
    const SDL_GamepadType type = PlayerOneType();
    std::string text;
    for (const uint32_t native : buttons) text += (text.empty() ? "" : " + ") + ButtonName(native, type);
    return text;
}

std::string PadLabel(int hotkey) {
    const std::vector<uint32_t> chord = PadCombos::HotkeyChord(hotkey);
    return chord.empty() ? std::string("None") : ButtonsLabel(chord);
}

std::string HowToPress(int hotkey) {
    const std::string keys = KeyLabel(hotkey), pad = PadLabel(hotkey);
    if (keys == "None") return pad == "None" ? std::string() : pad;
    return pad == "None" ? keys : keys + " or " + pad;
}

bool KeyIsHotkey(int scancode) {
    std::lock_guard<std::mutex> lock(g_mutex);
    LoadLocked();
    return std::any_of(g_keys.begin(), g_keys.end(), [&](const std::vector<int>& keys) {
        return std::find(keys.begin(), keys.end(), scancode) != keys.end();
    });
}

void Poll() {
    uint32_t pad = PadCombos::TakeHotkeyPresses();
    std::array<bool, kCount> fire{};
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        LoadLocked();
        const bool capturing = g_capture.active || PadCombos::HotkeyCapturing() || Keybinds::Capturing() >= 0;
        for (int hotkey = 0; hotkey < kCount; ++hotkey) {
            const auto& keys = g_keys[hotkey];
            const bool held = !keys.empty() && std::all_of(keys.begin(), keys.end(), KeyDown);
            fire[hotkey] = held && !g_keysHeld[hotkey] && !capturing;
            g_keysHeld[hotkey] = held;
        }
        if (capturing) pad = 0;
    }
    for (int hotkey = 0; hotkey < kCount; ++hotkey) {
        if (fire[hotkey]) Fire(hotkey, "keyboard");
        else if ((pad & (1u << hotkey)) != 0) Fire(hotkey, "controller");
    }
}

void BeginKeyCapture(int hotkey) {
    std::lock_guard<std::mutex> lock(g_mutex);
    LoadLocked();
    g_capture = {};
    if (hotkey < 0 || hotkey >= kCount) return;
    g_capture.active = true;
    g_capture.hotkey = hotkey;
    for (int i = 0; i < SDL_SCANCODE_COUNT; ++i) g_capture.heldAtStart[i] = KeyDown(i);
    g_capture.idleSinceNs = SDL_GetTicksNS();
}

bool KeyCapturing() {
    std::lock_guard<std::mutex> lock(g_mutex);
    return g_capture.active;
}

void CancelKeyCapture() {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_capture.active = false;
}

KeyCaptureResult PollKeyCapture(KeyCaptureStatus& status) {
    std::lock_guard<std::mutex> lock(g_mutex);
    KeyCapture& c = g_capture;
    status = {};
    if (!c.active) return KeyCaptureResult::Cancelled;
    std::vector<int> now;
    for (int i = 0; i < SDL_SCANCODE_COUNT; ++i) {
        const bool down = KeyDown(i);
        if (!down) c.heldAtStart[i] = false;
        if (down && !c.heldAtStart[i]) now.push_back(i);
    }
    // Escape keeps the old keys; Delete or Backspace on its own leaves none.
    if (std::find(now.begin(), now.end(), SDL_SCANCODE_ESCAPE) != now.end()) {
        c.active = false;
        return KeyCaptureResult::Cancelled;
    }
    if (c.held.empty() && now.size() == 1 && (now[0] == SDL_SCANCODE_DELETE || now[0] == SDL_SCANCODE_BACKSPACE)) {
        c.active = false;
        g_keys[c.hotkey].clear();
        SaveLocked(c.hotkey);
        return KeyCaptureResult::Cleared;
    }
    const auto has = [](const std::vector<int>& list, int code) { return std::find(list.begin(), list.end(), code) != list.end(); };
    c.held.erase(std::remove_if(c.held.begin(), c.held.end(), [&](int code) { return !has(now, code); }), c.held.end());
    const bool changed = std::any_of(now.begin(), now.end(), [&](int code) { return !has(c.held, code); });
    for (const int code : now) {
        if (!has(c.held, code)) c.held.push_back(code);
    }
    const uint64_t t = SDL_GetTicksNS();
    if (c.held.empty()) {
        c.heldSinceNs = 0;
        if (t - c.idleSinceNs >= kIdleNs) {
            c.active = false;
            return KeyCaptureResult::Cancelled;
        }
        return KeyCaptureResult::Running;
    }
    c.idleSinceNs = t;
    if (c.heldSinceNs == 0 || changed) c.heldSinceNs = t;
    status.held = KeysLabel(c.held);
    status.secondsLeft = static_cast<int>((kHoldNs - std::min(kHoldNs, t - c.heldSinceNs) + 999'999'999) / 1'000'000'000);
    if (t - c.heldSinceNs < kHoldNs) return KeyCaptureResult::Running;
    c.active = false;
    if (c.held.size() > kMaxKeys) {
        status.refusal = "Hold one, two or three keys.";
        return KeyCaptureResult::Refused;
    }
    // Not a key the game plays (it would do both), nor one of the port's own (F10, F11, Escape, the mute key).
    const int32_t mute = RuntimeConfigFile::MuteHotkey(-1);
    for (const int code : c.held) {
        for (int action = 0; action < Keybinds::kActionCount; ++action) {
            if (Keybinds::Bound(action, code)) {
                status.refusal = KeyName(code) + " plays the game (" + Keybinds::ActionName(action) + ").";
                return KeyCaptureResult::Refused;
            }
        }
        if (code == SDL_SCANCODE_F10 || code == SDL_SCANCODE_F11 || code == mute) {
            status.refusal = KeyName(code) + " has a job of its own.";
            return KeyCaptureResult::Refused;
        }
    }
    for (int other = 0; other < kCount; ++other) {
        if (other == c.hotkey || g_keys[other].size() != c.held.size()) continue;
        if (std::all_of(g_keys[other].begin(), g_keys[other].end(), [&](int code) { return has(c.held, code); })) {
            status.refusal = std::string("Those keys are already ") + kNames[other] + "'s.";
            return KeyCaptureResult::Refused;
        }
    }
    g_keys[c.hotkey] = c.held;
    SaveLocked(c.hotkey);
    g_keysHeld[c.hotkey] = true;  // still held: not a press of the new hotkey
    return KeyCaptureResult::Set;
}

void ResetDefaults() {
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        for (int hotkey = 0; hotkey < kCount; ++hotkey) {
            g_keys[hotkey] = {kDefaults[hotkey]};
            SaveLocked(hotkey);
        }
    }
    PadCombos::ResetHotkeyChords();
}

} // namespace PortHotkeys
