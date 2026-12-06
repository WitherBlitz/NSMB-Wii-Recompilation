#pragma once
// Save states (standalone_save_state.cpp): one quick slot, saved and loaded from the Settings window, the
// keyboard (F5 / F9 by default) or a held controller chord (View + RB / View + LB by default); taken at
// the scheduler's idle loop after a VI retrace.
#include "ppc_runtime.h"

#include <atomic>
#include <filesystem>
#include <string>

namespace StandaloneState {

void RequestSave();
void RequestLoad();
// A save or load waits for the scheduler's idle loop. In some scenes the game rarely idles there: it waits
// for the next retrace in the present (vi.cpp, paced GXCopyDisp) instead, so while a request is pending the
// present skips that wait and the game waits in VIWaitForRetrace, which idles.
bool RequestPending() noexcept;

// Why a save or load can't be asked for right now (LAN play, the game not started yet), else empty.
std::string Unavailable();

// vi.cpp, at the end of each retrace: arms the next idle-loop pass when a request (or a probe) is due.
void OnRetraceEnd() noexcept;

// os_scheduler.cpp, at the top of each idle-loop pass (no guest thread is runnable there).
extern std::atomic<bool> g_armed;
extern uint32_t g_idlePasses;  // every idle-loop pass (diagnostics: a request that waits logs it)
inline bool Armed() noexcept {
    ++g_idlePasses;
    return g_armed.load(std::memory_order_relaxed);
}
void AtIdle(CpuContext* cpu);

// The quick slot's file (the Settings window shows when it was written); it may not exist yet.
std::filesystem::path QuickSlotPath();

// The last outcome ("State saved", "Couldn't load the state: ..."), while it is still shown; empty
// otherwise. Drawn by settings_overlay.cpp.
std::string Notice();
void SetNotice(const std::string& text);

}  // namespace StandaloneState
