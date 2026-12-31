# Building and testing

```bash
python tools/audit_3ds.py ports/<game>   # MANDATORY BEFORE compiling or running Azahar (F1-F8)
bash tools/build.sh platform-test        # runs tools/audit_3ds.py automatically before make
python tools/emutest.py platform-test mods.txt
```

- **Pre-build gate (BEFORE compiling and BEFORE the emulator):** always run `python tools/audit_3ds.py <port_dirs>` first and resolve all `ERROR` findings across the 8 universal bug families ([families.md](families.md)). For release builds also pass `--romfs <dir>` and `--bin <code.bin>`.

- The program reads `autotest.txt` from the SD card, presses the buttons itself, writes a log and screenshots. Format: `common/platform-test/tests/README.md`.
- Close every change with a line `#! field sign number`. Look at the screenshots yourself: the automatic check does not see hidden text or a hero behind a wall.
- The emulator is a separate copy in `build/azahar`. Do not touch the user's settings and saves.

## PC game (common/win32)

- Normal build: the checks `mods`, `targets`, `tiles`, `stereo`, `sound`, `input`. Run: `emu.py FOLDER SECONDS 0 CHECK`. All six are needed after every change that gets into the shared build.
- The robot walks the levels: `CC_EXTRA=-DWALK`, run with `play` or `play CAMPAIGN`. The level is set by `goto.txt`, the section by `sect.txt`.
- Measuring is `-DPROF`, comparing rewritten functions is `-DSKINTEST`. Details are in `common/win32/README.md`.
- Start the emulator only through the script: no window, no sound. At most three copies at a time, each with its own folder. Close only your own, by the full path to the file.
- Test mods as thoroughly as the game: they go beyond the limits the engine was designed for and find errors the game itself does not show.

## Pitfalls

The full table "symptom – cause – fix": [problems.md](problems.md).

- The standard devkitPro Makefile breaks when run from Git Bash: environment variables get lost between shells. That is why `tools/port.mk` has one level and full paths.
- `DEVKITPRO` in the system points to `/opt/devkitpro`, which does not exist.
- Without `TMP`, gcc writes temporary files to `C:\WINDOWS` and fails.
- Python on this machine prints in cp1252: switch the output to UTF-8.
- Azahar's replacement font lacks one Russian letter (U+0451). The console has its own font.
- Frame time in Azahar says nothing about console speed. Only a before-and-after comparison on one scene is useful.
- Azahar counts one CPU instruction as one cycle and ignores the cache, memory and GPU work. "30 frames in the emulator" is not a promise for the console; write exactly that into the README.
- **Before a run make sure the build is new:** the `.elf` is newer than the change and the build log has no errors. Otherwise you are testing the old program.
- Two emulators side by side need two folders of their own (in Burnout 3 the key `EMU=2`). Their saves differ: a run without a profile loops in the menu and does not count as a check.
- **After every run search for `unmapped` in the emulator's `user/log/azahar_log.txt`.** The emulator lets a read or write at an empty address pass, the console crashes on it. Normally there are zero such lines; turn the `PC` address into a source line with `arm-none-eabi-addr2line`. `common/win32/emu.py` looks for them itself and reports an error.
- **Short runs do not see leaks.** Before a build is handed over, the whole game must be played in one run: the robot leads the hero through the levels, the log records the memory in use. Example: `common/win32/test_walk.c`. In XXL this found a thread leak (a freeze after ~400 loads) and a read through a null pointer.
- **The robot helping itself is not yet a port error.** Look at the screenshots of that spot first. In XXL the robot "stood still" on a slide although the hero was moving: the hero's position in memory freezes during it.
- **One clean run is not enough.** The freeze in the crowd of Cesar's Challenge appeared only in the third minute of battle. Hold a heavy scene for at least 5 minutes.
- **On a freeze** the log has watchdog lines: registers and return addresses. If a register points to itself, look for a list closed into a loop.
- **Turn the null-pointer guard off in the robot's build,** otherwise it hides the error from the emulator.
- Azahar forgives errors on which the real GPU hangs. Compare drawing code with the hardware documentation ([recon.md](recon.md)) and check it on the console.

## A check must not read someone else's result

- Before installing a CIA into the test emulator, delete the previous installation of the same game. Otherwise `.app` files pile up in the folder and the old program starts (happened on 27.12.2026).
- Decide "installed" by the folder of exactly this game (`title/00040000/ID`). If you count every `.app` in the emulator, a neighbouring game passes for the new one and the installation is cut short (happened on 28.12.2026).
- Delete the previous `run.txt` before a run. If a run was stopped by timeout, the old log looks like a new one.
- A log without the line `done` does not count as passed. Repeat it alone with `WAIT=60` and find out whether it is a freeze or a lack of time.

## Autonomous pre-hardware defect audit (before any human test)

Azahar forgives GPU hazards and performance bottlenecks that freeze real New 3DS hardware, turn the screen solid black, or tank frame rate to 4–6 FPS. To catch these on the **first porting attempt** without human testing, run these 5 mandatory checks at Stages 4, 8, and 10:

1. **Zero tolerance for `unmapped` in `azahar_log.txt`:** any `unmapped Read/Write` line is an immediate blocker. Run `arm-none-eabi-addr2line -f -e xxl.elf <PC>` and fix it immediately (this catches crashes like `C3D_TexBind(1/2, NULL)` reading `tex->param` at `+0x0C` before touching hardware).
2. **PICA200 first-frame (`frame <= 10`), D-cache & shader hazard audit:**
   - **Explicit D-cache flush (`GSPGPU_FlushDataCache` / `C3D_TexFlush` / `DSP_FlushDataCache`)** is called on EVERY `linearAlloc` buffer written by CPU and read by GPU/DSP (dynamic vertex/index rings `ring[]`, `glBufferData`, FCRAM textures, NDSP PCM wavebufs) — missing flushes pass in Azahar and hang real 3DS hardware (caught on frame 4 of Burnout 3);
   - all unused shader inputs are initialized via `C3D_FixedAttribSet` / `AttrInfo_AddFixed`, every `rsq`/`rcp`/`lg2` in `.v.pica` shaders guards against `0`/negative inputs, no draw call sets `normN=1` without normals or reads `TEXn` (RGB or `ALPHAARG`) when `tex[n] == NULL`, no duplicate `C3D_RenderTargetClear` fires before the first draw, and render-to-texture FBOs call `C3D_FrameSplit(0)` before sampling;
   - all textures are PoT in `[8, 1024]` with `maxLevel <= C3D_TexCalcMaxLevel(w, h)` (floor `8×8`), `C3D_GetCmdBufUsage() < 0.85`, and every vertex shader passes a startup `selftest()`.
3. **PICA200 hardware budget audit on heavy 3D scenes (even when Azahar shows 30 FPS):** if Level 1 exceeds `45,000` triangles/frame or `200` draw calls/frame, verify before shipping:
   - a zero-branch fast vertex shader (`gfx_fast.v.pica`, ~16 instructions) handles ~80%+ of unlit 1-tex 3D geometry;
   - opaque and `ONE+ZERO` draws use `C3D_ColorLogicOp(GPU_LOGICOP_COPY)` instead of `C3D_AlphaBlend` (hardware blend forces VRAM Read-Modify-Write and halves fillrate);
   - on-chip `VRAM` actually holds active level textures (not sitting idle at 4.5 MB free), while keeping >=1.2 MB headroom and emitting `__dsb()` after direct CPU VRAM writes;
   - native game mipmap settings are preserved (never force synthetic `automip` over `O_LEVELS == 1` texture atlases or override `D3DTEXF_NONE` / `GPU_LINEAR` mipmap filtering);
   - if 3D exceeds `60,000` triangles/frame, dynamic `800×240` menus / `400×240` 3D gameplay (with ~15-frame debounce) is active.
4. **Programmatic + visual screenshot check across ALL display modes:** for every mode (`800×240` menu, `400×240` 3D gameplay, `3D`), assert via Python `PIL.Image.getextrema()` that the image is NOT solid black (`max > 15`, PNG > 5 KB) AND visually inspect the actual 3D gameplay PNGs — a zero-error log never detects an unlinked `C3D_RenderTargetSetOutput` black screen.
5. **Release binary, RomFS, `.rsf`, `/luma/titles/`, and explicit-parameter scan:** statically scan all `.c`/`.inc`/`.pica` for manual `C3D_Tex` missing `GPU_TEXTURE_ETC1_PARAM`, cross-core `GSPGPU_FlushDataCache`/`DSP_FlushDataCache`/`C3D_TexFlush` (must use `svcFlushProcessDataCache`), and unguarded `rcp`/`rsq`/`lg2` (including `XYZRHW` `pos.w <= 0`); scan release `code.bin` bytes to assert ZERO test strings (`tour.txt`, `seq.txt`, `DRAW_DIAG`) leaked in and the expected version string is present; verify every RomFS file is `< 2 GiB` (32-bit `off_t`) with normalized case; verify `.rsf` includes `ir:rst` (C-Stick/ZL/ZR) and `cfg:u`; guard `gfxSetWide(true)` against `CFG_MODEL_2DS`; handle raw negative `soc:U` `SO_ERROR` values (`-26`, `-7`, `-6`, `-38`) alongside POSIX `errno`; remove stale `/luma/titles/<TID>/` overrides whenever reinstalling a full CIA.
