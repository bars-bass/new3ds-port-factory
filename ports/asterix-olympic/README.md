# Asterix at the Olympic Games (2007) for New 3DS

**Status (29.12.2026): the full game (disc levels + demo executable, LZ4-compressed `olympic-small.cia` — ~879 MB) runs in the emulator.** Menus, all 12 levels, and all 9 Olympic events (story states `10015..10023`, 55–59 fps in emulator, 0 crashes, 0 memory errors) open and run. Saving via the demo executable and running on real hardware are not confirmed yet.

- 2007 demo (`gamedata/asterix-olympic-demo`), DRM-free, 19,496 functions. Installer was not executed.
- Separate title: `build/release/olympic-demo.cia`, 638 MB, Title ID `000400000FB3A300`, directory `/3ds/olympic`.
- In Azahar from the installed CIA: language select, menu, temple, dialogue, 13–16 fps, 75 s with no crashes.
- **Tight memory.** Standard 60 MB and even 72 MB were insufficient: 40 textures failed to allocate and the game halted. Works in 90 MB low-memory mode (`LEAN` in `common/win32/games.py`). Requires a CIA: `.3dsx` only receives 96 MB rather than 124 MB. At 98 MB, GPU and audio run out of space.
- The game reads files asynchronously: reads must complete asynchronously rather than immediately (`h_ReadFile2` in `more.c`), otherwise level loading hangs.
- "Press ENTER" prompt: press A.
- **Full game.** Per PCGamingWiki, the European disc uses TAGES 5.5 + Solidshield, and the Russian disc uses StarForce 5.5. No DRM-free release was found; DRM is not bypassed.

```bash
P=tools/_venv/Scripts/python; D=gamedata/asterix-olympic-demo
$P ports/asterix-xxl2/build2.py $D/GameModule.elb build/olympic 64 6c6cd9,452580,454df0
$P ports/asterix-xxl2/gen2.py $D/GameModule.elb build/olympic
python -X utf8 tools/x86aot/cc.py build/olympic 6
bash ports/asterix-xxl2/cia_test.sh olympic asterix-olympic-demo GameModule.elb 62 "-DAUTO_A=40000 -DAUTO_GO=40000 -DAUTO_STEP=1 -DAUTO_DIR=11500"
```

## Own disc (inspected 27.12.2026, nothing executed)

3.95 GB European 2007 disc: English, German, Spanish, Italian, Dutch; no Russian. Windows Defender found no threats (executables and unpacked package scanned).

- **Data is usable.** `InstallModule.elb` is an NSIS archive readable by 7-Zip without running the installer: all 12 levels (`LVL000`–`LVL011`) and text. Voices, music, and videos sit unencrypted on the disc. Headers of levels 0, 2, and 11 match the demo byte-for-byte with the same format. Language IDs are shifted: 0 on disc = 1 in demo.
- **Disc executable is unusable.** Both `GameModule.elb` binaries are encrypted (TAGES 5.5.2.8 and Solidshield, `tdvm.dll`). DRM is not bypassed.
- **Side-by-side `AsterixJO_game.exe` is rejected.** Its code is unencrypted, but its Atari signature is invalid and sections look like a memory dump (likely cracked). No such file exists on the disc and the build date differs (09.01.2008).
- **Demo executable + disc levels: files are compatible.** Owner confirmed ownership of the disc. Checked statically (`build/olycheck/reg.py`) without running the game:
  - all 12 level tables declare 1,543 object classes, matching the demo; levels use 382 classes, all present in the demo executable including 17 unused by demo levels;
  - the loader accepts any level index (`40AC50`) with no range rejection; the rest of the binary has not been audited for limits;
  - heaviest bundle (level 2: level, language, sector) is 26.3 MB on disk vs 25.4 MB in the demo; all others are smaller;
  - advantage: addresses and translated demo code stay unchanged;
  - unverified at that step: inter-level transitions, menus/saves with disc `GAME.KWN`, real runtime memory.
- Levels and text unpacked to `gamedata/asterix-olympic` (454 MB); voices, music, and videos remain in the disc image for now.

## Full game in the emulator (27.12.2026)

`python ports/asterix-olympic/full.py gamedata/asterix-olympic gamedata/asterix-olympic-port` adapts disc levels for the demo binary by adding one field to the game manager and fixing offsets. See the script for details.

- Menus and all levels 0–11 load within the memory budget (peak 75 MB of 90 MB).
- Levels 1, 2, 3, 6, 8, 9, and 10 open and render. The game performed transitions 7→3 and 9→3 on its own. Levels were opened, not played through.
- **Levels 4, 5, and 11 — resolved (28.12.2026).** The bug was in the test jump harness, not the levels: it jumped without a spawn point, story state, or valid event ID. Now it uses the same calls as "New Game" and story progression, and all three open cleanly.
- **Demo farewell screen** triggers only via timer (disabled) or message `0x266A`; disc levels never send it.
- **"New Game".** The demo executable reads the start target from button metadata, which is empty in the disc menu, causing a bounce back to the menu. The port falls back to the start point already chosen by the game: level 1, sector 1 (`f_00555880` in `kal2.c`). Verified: intro, forest, running, second hero, tutorial hints, pause, ~32 fps in emulator.
- **Disc videos:** `vid.py` converts 87 videos (49 story), 310 MB. The static menu backdrop is encoded as 3 frames spanning the full duration: previously it re-converted every frame and ran at 4 fps; now 52 fps.
- **Demo timers** (30 s idle and 360 s session limit) were lifted on 28.12.2026 at the disc owner's request via `ports/asterix-xxl2/limits.c` (not published here), verified the same way as XXL 2.
- Verification: build with `-DKAL_TOUR`, list in `/3ds/olympic/tour.txt`: `seconds level`, `level:sector`, or `level*100 + spawn`; `9999` waits for "New Game", `10000 + N` sets story state N, `9998` stays put.
- Internals: game manager `+6C` points to a struct (`+8` current spawn, `+C` levels, `+18` states). Level struct: `+1C` ID, `+3C` spawns, `+44` count. `525560(spawn)` triggers transitions. Sectors are 1-based; `STRxx_` filenames are 0-based.

## Screen, button prompts, and camera (28.12.2026)

- 4:3 world, menus, and videos fill the entire top screen. In-level HUD stays centered without stretching (`wide_2d` in `kal2.c`).
- **3DS button icons:** `python ports/asterix-olympic/keys.py gamedata/asterix-olympic gamedata/asterix-olympic-port` redraws button glyphs in bitmap fonts and updates prompt text across five languages. Run after `full.py`.
- **C-Stick:** the game inverts horizontal camera rotation only; the port corrects this. Toggleable via the "Camera" option in the bottom-screen menu.

## Controls

Layout matches XXL 1 (27.12.2026): in-level B = jump, A = attack, Y/X = actions; in menus/pause A = confirm, B = back. PC builds confirm jump and attack visually, pause opens with START and closes with A/B. Menu vs gameplay state is detected by `pad_play` in `ports/asterix-xxl2/kal2.c` (game manager state 6 and not paused; "back" is button 2 rather than 3). **Fixed 28.12.2026:** the earlier check always returned "menu" on disc levels, leaving menu bindings active. Verified via full-game screenshots: jump, attack, pause, back, confirm. Untested on console.
