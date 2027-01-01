# DBC14 Android (unofficial)

An unofficial Android port of the Steam PC version of Don Bradman Cricket 14 (Windows, 32-bit, Direct3D 9), made by Shadow Xavier.
**You need your own copy of the game.** Nothing of the game is in this repository or in its APKs: no code, no pictures, no sound.

Latest updates and other games: [volvisionmods.com](https://volvisionmods.com)

## Play
1. Install the newest APK from [Releases](https://github.com/xav12k/dbc14-android/releases).
2. Copy your game folder from the PC to the phone (Steam: `steamapps/common/DBC14`, the one with `cricket14.exe`), for example into `Download`.
3. Open the app: it finds the folder by itself. Press PLAY.

New versions show up in the app by themselves, with what is new in them.

## How it works
- The app (home screen, settings, touch controls, updates, Report a problem) is the one of Shadow Xavier's GALVAN Android port.
- The runtime is the one of Shadow Xavier's Fire Pro Wrestling World Android port: it runs the game's 32-bit x86 code with an
  interpreter and translates code that runs often to ARM64 (`runtime/src/x86interp.c`, `runtime/src/jit_arm64.c`), answers the
  Windows calls itself (`runtime/src/hle_*.c`) and draws Direct3D 9 through DXVK on Vulkan (`gfx/`). No Wine and no other emulator.
- The first log of a game lists every Windows function it needs that the runtime does not have yet (`[missing-import]` lines).

The earlier Xbox 360 recompilation work is on the branch `xbox360-recomp`.

## Thanks
The runtime starts from **UltraStreetFighterIVPCRecomp by BelmanteGu** (https://github.com/BelmanteGu/UltraStreetFighterIVPCRecomp),
used with the author's permission. DXVK (zlib), SDL3 (zlib), libadrenotools (BSD-2-Clause), etcpak (BSD-3-Clause), Mesa Turnip (MIT).
See LICENSE, NOTICE and THIRD_PARTY_NOTICES.md.

Don Bradman Cricket 14 is a trademark of its owners. This project is not made, checked or supported by them.
