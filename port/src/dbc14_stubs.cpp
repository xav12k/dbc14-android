// dbc14 - small replacements for pieces that lived in the WWE-only hook files (frame counters, cvars).
// Frame pacing hooks for this game come later; until then these keep their last neutral values.
#include <atomic>
#include <cstdint>

#include <rex/cvar.h>

REXCVAR_DEFINE_BOOL(dbc14_show_fps, false, "DBC14", "Show an FPS counter");
REXCVAR_DEFINE_BOOL(dbc14_mods, true, "DBC14", "Load files from the mods folder");
REXCVAR_DEFINE_BOOL(dbc14_quit_entry, false, "DBC14", "Unused (kept for the settings menu)");

std::atomic<uint32_t> g_dbc14_fps_x10{0};
std::atomic<uint32_t> g_dbc14_worst_frame_us{0};
std::atomic<uint64_t> g_dbc14_present_count{0};

bool Dbc14SceneAt60() { return true; }
uint32_t Dbc14StepEffectiveRate() { return 0; }
