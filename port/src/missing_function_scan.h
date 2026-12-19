// dbc14 - startup diagnostic: find code reached only through pointer tables in the game's data.
// Adapted from an earlier port's src/missing_function_scan.h (BSD 3-Clause).
//
// Static analysis can't see functions that are only ever called through a pointer stored in data
// (static-initialiser tables, vtables without RTTI, callback tables). At runtime they stop the game with
// "[FATAL] Call to invalid or unregistered function at guest address 0x...", one per run.
//
// This scans the loaded image (outside the code range) for big-endian words that point into the code
// range but aren't registered functions, and logs them in two groups: "candidate" (an adjacent word in
// the same table IS a registered function, e.g. initialiser tables, vtables) and "lone" (mostly switch
// jump-table labels). Neither group is trusted as-is: each target is classified offline against the
// generated code (uncovered gap vs. inside a function) before it goes into the manifest.

#pragma once

#include <rex/image_info.h>
#include <rex/logging.h>
#include <rex/runtime.h>
#include <rex/system/function_dispatcher.h>

#include <cstdint>
#include <map>

namespace dbc14 {

inline void ScanForUnregisteredFunctionPointers(rex::Runtime* runtime, const rex::PPCImageInfo& image,
                                                size_t max_logged = 5000) {
  auto* memory = runtime->memory();
  auto* dispatcher = runtime->function_dispatcher();
  const uint32_t code_begin = image.code_base;
  const uint32_t code_end = image.code_base + image.code_size;

  auto read_be32 = [&](uint32_t guest) {
    const uint8_t* p = memory->TranslateVirtual<const uint8_t*>(guest);
    return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | uint32_t(p[3]);
  };
  auto in_code = [&](uint32_t v) { return v >= code_begin && v < code_end && (v & 3) == 0; };
  auto registered = [&](uint32_t v) { return in_code(v) && dispatcher->GetFunction(v) != nullptr; };

  // target -> first data address it was seen at (sorted by target for easy reading)
  std::map<uint32_t, uint32_t> table_hits, lone_hits;
  size_t scanned = 0;
  const uint32_t image_end = image.image_base + image.image_size;
  for (uint32_t addr = image.image_base; addr + 4 <= image_end; addr += 4) {
    if (addr >= code_begin && addr < code_end) {
      addr = code_end - 4;  // skip the code itself; loop increment lands on code_end
      continue;
    }
    ++scanned;
    uint32_t v = read_be32(addr);
    if (!in_code(v) || dispatcher->GetFunction(v) != nullptr) continue;
    bool prev_ok = addr >= image.image_base + 4 && registered(read_be32(addr - 4));
    bool next_ok = addr + 8 <= image_end && registered(read_be32(addr + 4));
    (prev_ok || next_ok ? table_hits : lone_hits).emplace(v, addr);
  }

  REXLOG_INFO("[dbc14][scan] scanned {} data words in 0x{:08X}-0x{:08X} (code 0x{:08X}-0x{:08X} skipped)", scanned,
              image.image_base, image_end, code_begin, code_end);
  REXLOG_INFO("[dbc14][scan] unregistered code pointers: {} next to a registered fn, {} lone "
              "(lone ones are mostly jump-table labels; classify against generated code before use)",
              table_hits.size(), lone_hits.size());
  size_t n = 0;
  for (const auto* hits : {&table_hits, &lone_hits}) {
    const char* kind = hits == &table_hits ? "candidate" : "lone";
    for (const auto& [target, where] : *hits) {
      if (n++ >= max_logged) break;
      REXLOG_INFO("[dbc14][scan] {} 0x{:08X} (pointer at 0x{:08X})", kind, target, where);
    }
  }
  if (n > max_logged) REXLOG_INFO("[dbc14][scan] ... {} more not logged", n - max_logged);
}

// Second scan: code that follows a function terminator (blr / bctr) but isn't a registered function. In a
// threaded interpreter the handlers are reached through a table built at run time, so they never show up as
// pointers in the data and are only found one at a time ("invalid or unregistered function"). Every handler
// ends in bctr/blr, so the next word after one is the start of the next handler. Targets that are really labels
// inside a generated function are filtered out offline (tools/phone/addfuncs.sh). Logged as "candidate".
inline void ScanCodeAfterTerminators(rex::Runtime* runtime, const rex::PPCImageInfo& image) {
  auto* memory = runtime->memory();
  auto* dispatcher = runtime->function_dispatcher();
  const uint32_t code_begin = image.code_base;
  const uint32_t code_end = image.code_base + image.code_size;
  auto read_be32 = [&](uint32_t guest) {
    const uint8_t* p = memory->TranslateVirtual<const uint8_t*>(guest);
    return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | uint32_t(p[3]);
  };
  size_t n = 0;
  for (uint32_t addr = code_begin; addr + 8 <= code_end; addr += 4) {
    uint32_t w = read_be32(addr);
    if (w != 0x4E800020u && w != 0x4E800420u) continue;  // blr, bctr
    uint32_t next = addr + 4;
    uint32_t nw = read_be32(next);
    if (nw == 0 || nw == 0x60000000u || nw == 0x7FE00008u) continue;  // padding / trap
    if (dispatcher->GetFunction(next) != nullptr) continue;
    REXLOG_INFO("[dbc14][scan] candidate 0x{:08X} (follows terminator at 0x{:08X})", next, addr);
    ++n;
  }
  REXLOG_INFO("[dbc14][scan] code after terminators not registered: {}", n);
}

}  // namespace dbc14
