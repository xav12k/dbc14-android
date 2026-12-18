// dbc14 Android: what runs once per guest frame on the phone, and the frame counter the launcher's FPS overlay
// (FpsOverlay.java) reads. Included once, from dbc14_app.h (main.cpp): the headers below define cvars.
//
// framerate_hook.cpp already sees every guest present (Dbc14OnGuestPresent, the D3D Swap hook) and counts it in
// g_dbc14_present_count; on Android it then calls Dbc14AndroidOnPresent below. The pieces come from the user's
// WWE 2K17 Android port (frame_counter.h there), minus the parts tied to WWE 2K17's memory layout.
#pragma once

#if defined(__ANDROID__)

#include <jni.h>

#include <atomic>
#include <chrono>
#include <cstdint>

#include <rex/logging.h>
#include <rex/memory/utils.h>
#include <rex/system/kernel_state.h>

#include "android_perf.h"
#include "android_perf_hint.h"
#include "thread_stats.h"

extern std::atomic<uint64_t> g_dbc14_present_count;  // framerate_hook.cpp
bool Dbc14SceneAt60();                                // framerate_hook.cpp
uint32_t Dbc14StepEffectiveRate();                    // framerate_hook.cpp: 30 while the real-time 30 step is on

namespace dbc14::android_frame {

// The game's timing struct (framerate_hook.cpp, TU4): +8 = the fps the game runs at (60, or 30 in entrances and
// victory scenes unless dbc14_60fps keeps them at 60).
inline constexpr uint32_t kTimingStruct = 0x838DC7A8u;

inline uint32_t GameFps() {
  auto* memory = REX_KERNEL_MEMORY();
  if (!memory) return 60;
  const uint32_t fps =
      rex::memory::load_and_swap<uint32_t>(memory->TranslateVirtual<const uint8_t*>(kTimingStruct + 8));
  if (const uint32_t step = Dbc14StepEffectiveRate()) return step;  // real-time 30 step (word kept at 60)
  if (Dbc14SceneAt60()) return 60;
  return fps == 30 || fps == 25 ? 30 : 60;
}

inline void OnPresent() {
  const uint64_t n = g_dbc14_present_count.load(std::memory_order_relaxed);
  if (n == 1 || n % 1800 == 0) REXLOG_INFO("[dbc14] guest frame {}", n);
  if (n % 900 == 0) dbc14::threadstats::Report(n);
  const uint32_t game_fps = GameFps();
  {  // the phone's performance hint (android_perf_hint.h): tell the CPU governor the frame deadline
    static auto last = std::chrono::steady_clock::now();
    const auto now = std::chrono::steady_clock::now();
    dbc14::perf_hint::g_target_fps.store(int(game_fps), std::memory_order_relaxed);
    if (n > 60) dbc14::perf_hint::g_perf_hint.OnFrame(std::chrono::duration<double, std::milli>(now - last).count());
    last = now;
  }
  dbc14::perf::LimitFrame(game_fps);
}

}  // namespace dbc14::android_frame

void Dbc14AndroidOnPresent() { dbc14::android_frame::OnPresent(); }

extern "C" JNIEXPORT jlong JNICALL Java_com_dbc14_volvisionmods_GameActivity_nativeFrameCount(JNIEnv*, jclass) {
  static bool logged = false;
  if (!logged) {
    logged = true;
    REXLOG_INFO("[dbc14] FPS overlay is reading the frame counter");
  }
  return static_cast<jlong>(g_dbc14_present_count.load(std::memory_order_relaxed));
}

#endif  // __ANDROID__
