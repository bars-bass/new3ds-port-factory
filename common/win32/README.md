# win32 — Windows replacement layer for translated games

The shared core works on both PC and 3DS. The PC backend enables fast debugging; the 3DS backend builds and runs in Azahar and was verified on console for XXL.

```bash
P="tools/_venv/Scripts/python -X utf8"; EXE=gamedata/asterix-xxl/disc/GameModule.elb
$P common/win32/gen.py $EXE build/xxl     # Windows API call tables
$P common/win32/pc.py build/xxl 12        # PC build using Zig, ~30–50 s
bash common/win32/run.sh 10 0             # run: seconds, verbosity 0–2
```

For New 3DS, after `tools/x86aot/cc.py`:

```bash
python -X utf8 common/win32/n3ds.py build/xxl 6      # build/xxl/n3ds/xxl.3dsx, 8 MB
$P common/win32/cia.py build/xxl gamedata/asterix-xxl/game $EXE build/release/xxl.cia   # CIA, 530 MB
CIA=1 python -X utf8 common/win32/emu.py build/xxl 14 0 play     # test installed CIA (azahar.exe -i FILE)
python -X utf8 common/win32/emu.py build/xxl 20 0        # run game in Azahar and dump log
python -X utf8 common/win32/emu.py build/xxl 15 0 tiles  # 35 Direct3D checks: each tile color precomputed
python -X utf8 common/win32/emu.py build/xxl 15 0 targets # 41 checks: render-to-texture, copies, lines, reflections
python -X utf8 common/win32/emu.py build/xxl 15 0 input  # 43 input checks; gamepad read by the game's own code
python -X utf8 common/win32/emu.py build/xxl 20 0 1      # level 1 rendered through Direct3D calls
python tools/imgdiff.py build/xxl/n3ds/d3d_level.png build/shots/level-view/shot00.png diff.png
```

Level tests need `1.xlv` from [level-view](../level-view/README.md) on the emulator's SD card. Camera override can be placed in `/3ds/xxl/cam.txt`: `X Y Z YAW PITCH`.

## Three separate games

Pass `GAME=xxl|xxl2|olympic` before `n3ds.py`, `cia.py`, and `emu.py`; omitted defaults to XXL. Title ID, name, product code, and `/3ds/NAME` directory are defined in `games.py`, so all three coexist on the console without mixing saves. HOME Menu banner art is `DIR/art.png`, 400×200.

- `emu.py`: `DATA` and `MODULE` select another game's files, `CIA=1` launches the installed CIA, `NOCOPY=1` reads files strictly from the CIA.
- `GFX=gfx_soft` in `pc.py` — simple software renderer on PC to preview frames without a console.
- `more.c` — Windows APIs not used by XXL 1, including asynchronous file I/O.
- `split_fix.py` — pull individual fixed functions (`fix.c`) from a fresh translation without re-translating the entire binary.
- `.3dsx` gets 96 MB; CIA gets 124 MB. Always check memory usage on a CIA.
- The root game pointer for XXL 2 and Olympic is `KAL` in `games.py`. `GAME=xxl2 CC_EXTRA=-DKAL_PROBE pc.py DIR` logs changed struct fields (used to find the pause flag).

## Rendering on New 3DS

- Geometry buffers drawn in the previous frame are freed only after the GPU finishes (`gd_`, `drain` in `gfx_pica.c`).

- Guest memory lives in linear RAM so the GPU reads vertex buffers directly from it. Only frequently updated buffers are copied.
- Standard heap gets 16 MB (the game uses ~2 MB) and the rest goes to linear RAM via `__system_allocateHeaps` in `plat_3ds.c`. With the earlier 78 MB split, 43 textures failed to fit on level 2. Now all six levels allocate with zero failures; the tightest headroom is 20 MB during levels 2 and 3 (Azahar, 25.12.2026). The frame log prints both figures.
- The 640×480 screen scales down cleanly by 2× to 320×240 with black sidebars, preserving original aspect ratio.
- Frames of Gaul and Egypt match `level-view`: only 0.01% of pixels differ by more than 16/255. Depth comparison in the test is strict (`LESS`), matching `level-view`. With `LESSEQUAL`, two-sided leaves pick the opposite face, causing 0.42% pixel difference in Egypt.
- 663 draw calls take 16 ms of CPU in the emulator; unmeasured on console.
- **Frustum culling.** Static geometry chunks completely outside the view frustum are skipped. Bounds are computed once (capped at 10,000 vertices per frame). Output is pixel-identical: the level test compares 8 camera directions with and without culling across all six levels, both 2D and 3D.

| Full level | Draw calls | Culled (avg) | Frame prep, emulator |
|---|---|---|---|
| 1 | 663 | 401 | 16 → 10 ms |
| 2 | 1,391 | 798 | 205 → 76 ms (all textures do not fit simultaneously) |
| 3 | 1,075 | 618 | 26 → 17 ms |
| 4 | 1,205 | 842 | 29 → 16 ms |
| 5 | 1,056 | 669 | 27 → 16 ms |
| 6 | 350 | 225 | 9 → 5 ms |

  The test renders the whole level at once; RenderWare itself also culls invisible sectors, so real in-game savings are smaller.
- Texture pixels are evicted from guest memory after upload to the GPU and restored if the game locks the texture again.
- On boot the game allocates a single 33 MB block. With 52 MB total, menus load; headroom for large levels was not tested at that size.

- Render-to-texture, `StretchRect`, `ColorFill`, frame readback, partial clears, and scissor rect all work. Render targets reside in VRAM with their own depth buffers.
- PICA has no native lines or points; they are drawn as quads.
- The first texture row in PICA memory is the top of the image (`v = 1`). Verified with a four-corner color test (a solid color hides vertical flips).

Approximated or unsupported: spotlights are treated as point lights, spherical/projected texture coordinates are unimplemented, and render-target textures draw only mip level 0. Each occurrence is logged once.

## Stereoscopic 3D

Controlled by the console's 3D slider with smooth depth scaling. At zero, only one eye is drawn and level 1 is pixel-identical to 2D. Game code is untouched.

- Both eyes share a single 240×800 framebuffer. The second eye repeats only the draw call with an adjusted viewport and offset without switching targets. Shadows and reflections into textures render once.
- Parallax depends on camera distance; HUD, menus, and 2D elements stay on the screen plane.
- Far plane shifts by 3 pixels per eye at full slider (reduced from 6, which was too deep).
- Screen-plane convergence distance adjusts automatically (`focus()`): samples 96 depth points from the previous frame, takes the nearest, and multiplies by 1.25. A fixed distance of 5 caused close-ups to split between eyes. Scene cuts snap immediately; otherwise transitions smoothly.
- Override: `/3ds/xxl/3d.txt`, two numbers (far shift in pixels and screen-plane distance). If present, distance is fixed.
- Corruption bug in patch 007: `gfx_probe` splits the frame, and `C3D_FrameDrawOn` resets the viewport to the full target, causing the next draw call to render outside its eye. Any target change must force a viewport reset (`chg_ = 1`). Tested by `stereo` part 2.
- Cost: in the emulator, level 1 frame prep rose from 16 to 24 ms (full level, 663 calls). GPU renders twice as much; unmeasured on console.
- Known minor quirk: frame-to-texture copies read from the left eye.

## Widescreen ("Adaptive resolution")

Toggle in the "Mods & screen" menu, enabled by default, stored as the 3rd value in `/3ds/xxl/screen.txt`. Takes effect immediately.

- The 640×480 game frame stretches to 400×240 while the camera sees 1.25× wider. Vertical FOV stays unchanged, so proportions remain accurate.
- FOV is patched in camera function `0x5ACE10` (camera field `+10`, main camera `0x662EB8`). It also builds the view frustum, so edge objects are not clipped. Game binary is unmodified.
- Text, icons, and 2D art use the second camera (`0x662EBC`) and stay centered in 4:3; full-screen fades and bars stretch to the edges.
- Cost in emulator, level 2: 30.6 → 27.0 fps (25.0 with 3D). Unmeasured on console.
- Any newly added `API(x_…)` only enters the table after `gen.py`. In `build/xxl-new`, `winapi.c` was hard-linked to `build/xxl` — break the link before running `gen.py`.

```bash
D3=100 python -X utf8 common/win32/emu.py build/xxl 14 0 stereo   # 8 eye-separation checks; D3 sets slider % for any test
```

## Controls

XXL queries gamepads through DirectInput, so the console appears as a dual-stick gamepad with D-Pad and buttons. Keyboard input comes from window messages.

Bindings can be customized in `/3ds/xxl/keys.txt`, one per line: `A 1`, `START 9`, `L -1` (disabled), `SELECT k1` (DirectInput keycode 1 = Esc). `CSWAP 1` swaps C-stick axes; `DEAD 20` sets left-stick deadzone. Button indices come from `GAME.KWN`: 0 = jump / menu confirm, 1 = attack, 2 & 3 = actions (3 = menu cancel). Following Nintendo conventions, two layouts are used: in-level **B** = jump, **A** = attack, **Y**/**X** = actions; in menus/pause **A** = confirm, **B** = cancel. The port switches automatically (`pad_play`: active screen ID, 9 = gameplay). `keys.txt` overrides the in-level layout.

Default PC keys (per [PCGamingWiki](https://www.pcgamingwiki.com/wiki/Asterix_%26_Obelix_XXL)): arrows = move, F = action, Space = jump, camera = Left/Right Shift and Left/Right Ctrl, V = center. PCGamingWiki also notes the right stick is broken in the original PC game and fixed by the Quality of Life mod.

## New 3DS C-Stick

Rotates the camera by sending the game's keyboard keys (Shift and Ctrl; diagonals press two). Enabled by default since the original ignores the right gamepad stick. Digital key states mean tilt strength does not vary speed.

Menu option "Right stick": **camera** or **gamepad** (passes through as a real right stick for mods that restore it). Directions are remappable in `keys.txt` (`CAML`, `CAMR`, `CAMU`, `CAMD`, shared with touch camera). Verified in emulator via injected stick states; physical C-stick untested yet.

## Bottom screen

The game renders exclusively on the top screen, mirroring a single PC monitor. Bottom-screen mode is chosen in the menu ("Bottom screen") and saved in `/3ds/xxl/screen.txt` (second number = right stick).

| Mode | Behaviour |
|---|---|
| menu (default) | dark splash; tapping opens the menu |
| camera | drag rotates camera; two buttons emit gamepad buttons 11 & 12 (missing on 3DS); bottom bar opens menu |
| off | backlight turns off; tapping opens the menu |

- Touch camera sends keyboard keys (Shift/Ctrl) rather than right stick. Which Ctrl pitches up vs down is an initial assumption; remappable via `keys.txt`: `CAML k42`, `CAMR k54`, `CAMU k29`, `CAMD k157`. Extra buttons are `T1` and `T2`.
- Tested in emulator: mode switching, touches, and keys received by the game. Feel in gameplay and backlight shutdown on real hardware are untested.

## Pre-game top screen, updates, and watchdog

- In the campaign selector, the top screen shows the selected campaign artwork, followed by the game's loading screen until the first rendered frame. `.pic` files are generated by `tools/mods_art.py` from user assets. Custom art goes in `/3ds/xxl/pic/MOD_NAME.pic`.
- Updates are small CIAs containing only the executable and artwork, installed over the base game while keeping levels, mods, and saves: `cia.py ... build/release/xxl_patch002.cia --pics build/modkit/pic --update 2`. Patch number matches `--update`. First log line prints the update number.
- Update headers must carry the base game's Title ID (`0004000…`) in access control while other IDs use `000400E…` (`cxi_base` in `cia.py`). Even with the fixed ID, patch 002 installed on console but failed to launch (cause unresolved; emulator did not notice).
- Working replacement — Luma layeredFS / game patching: `cia.py build/xxl-new GAME GameModule.elb build/release/luma_patch003 --luma` produces `code.bin` and `exheader.bin` for `/luma/titles/000400000FB3A100/`, with artwork in `/3ds/xxl/pic/`. Confirmed working on real hardware (26.12.2026).
- Exit: `aptExit` must be called before `svcExitProcess`, otherwise HOME Menu's closing dialog hangs. If the game hangs, START+SELECT forces exit after 20 s.
- Watchdog: if frames stall for 20 s, `log.txt` logs a watchdog entry showing what the main thread and GPU are doing. Long loads can also trigger it.
- On startup, the log prints three GPU probe lines: clear, screen present, quad draw.
- Two PICA hardware rules that Azahar forgives (GBATEK, 3DS GPU Pitfalls): every shader output register must be written completely and once (this got real hardware past frame 1 to frame 3); vertex attribute sizes must sum to the exact stride (fixed in `bufs` in `gfx_pica.c`; patch 006 reached language select on console, 26.12.2026).
- Thread scheduling: `svcSleepThread(0)` on real hardware appears to yield only to equal-priority threads, whereas Azahar schedules any thread. Audio streaming threads had lower priority than main and starved (studio logo froze, audio looped). Their priority is now `0x2F` (above main), and yielding sleeps 1 µs. In tests the main thread never yields so this bug surfaces in Azahar too; long waits are logged.
- Never delete a shader while citro3d considers it active: the next bind inspects the old one. Call `gfx_prog` before deletion.
- Probe mode (`gfx_probe`) activates only when `/3ds/xxl/probe.txt` exists: each new draw pattern is rendered step-by-step (geometry, textures, full call) so the log pinpoints which call hung the GPU. Disabled during normal play as it corrupts frames and stutters.
- Frames skip waiting for VSync if already late (`vsync` in `gfx_pica.c`). `C3D_FRAME_SYNCDRAW` always waited ~8 ms on average. Level 2 in emulator jumped from 24 to 30 fps. Speed stats are logged every 10 s.
- Clean exit (`bye`): `ndspExit`, `gfxExit`, `aptExit`, then `__system_retAddr` (which notifies HOME Menu that the app closed; without it the closing popup hangs). Unverified on console yet.
- Test emulator runs on a hidden desktop (`hidden` in `tools/quiet.py`). Top screen is captured every 3 s at verbosity `30`.

## Full-playthrough verification ("robot")

`test_walk.c` is an automated playthrough bot. It guides both characters through sectors, squads, levers, and gates, waits through cutscenes, and checks whether the game itself registers level completion. Excluded from normal builds.

- Build: `CC_EXTRA=-DWALK`, then `n3ds.py` and `cia.py --luma`. Starting level is set via `/3ds/xxl/mods/goto.txt`. Run with `emu.py DIR SECONDS 0 play` (headless, muted).
- Log prefixes report sectors/levels cleared, robot interventions, and current position.
- A level ends at the event group triggered by its final cutscene; the robot locates that group and the zones leading to it automatically.
- On 26.12.2026 in Azahar, a single continuous run cleared levels 1–6, finale, menu, and looped back to level 1 in 73 minutes with zero crashes.
- What it does NOT verify: platforming jumps, ropes, puzzles (it clips through walls), or combat balance (large squads are resolved automatically after 9 s).
- Profiling: `CC_EXTRA="-DWALK -DPROF"` logs top hot guest functions every 8 s (resolve return addresses in disassembly).
- Obelix slide sequences (levels 2, 4, 5): hero position freezes while only the camera moves. The robot tracks the camera (prior to 26.12.2026 it mistook slides for stalls).
- Null-matrix trap: `CC_EXTRA="-DWALK -DTRAP" LD_EXTRA=-Wl,--wrap=f_005918b0` logs callers transforming points with a zero matrix.

Single command for everything: `python tools/robot.py` (flags and verdicts in `.claude/skills/port-3ds/robot.md`).

Bugs found by the robot:

- Every sector stream spawned a thread whose 64 KB stack and handle slot leaked; after ~400 loads the game froze. Now freed by `k_thread_done`.
- The game occasionally reads through a null pointer, reproducibly on level 2 transitioning from sector 9 to sector 10: the hero still stands on the unloaded sector's surface (class `0x6242B0`). Guest address 0 maps 4 MB before guest RAM and crashes real hardware. A 16 KB zero guard page (`plat_guest`) catches reads, while writes are logged and cleared (`plat_null`). Omitted in `-DWALK` builds so the emulator catches such reads.

## Fast native replacements

- `fast.c` replaces hot guest functions in native C: bone skinning, ground raycast, matrix multiply (`6212a0` selected by the game; `58e850` fallback unused), nearby entity loops (`449520`, `4499f0`), and crowd culling. Configured via `NAT` in `n3ds.py`. Original stays as `x_f_ADDR`, replacement as `s_f_ADDR`, bridged by a register-preserving `JUMP` thunk.
- Differential check: `CC_EXTRA="-DWALK -DSKINTEST"` runs both implementations and logs discrepancies. 26.12.2026: skinning — 20,000 calls, max error `1e-6`; ground — 6,000 calls, zero misses.
- If per-frame vertex buffers exceed 2 MB, `gfx_pica.c` allocates extra 1 MB chunks (needed in Unfair XXL level 6). When the GPU command list nears full, the remainder of the frame is dropped instead of triggering libctru's abort.

## Mods and menu

Tapping the bottom screen pauses the game (timers stopped, audio muted) and opens the "Mods & screen" menu. Everything is disabled until toggled on by the player.

```
/3ds/xxl/mods/NAME/mod.txt       name=Title, about=One line, group=Voices (mutually exclusive), mem=96 (low-memory mode)
/3ds/xxl/mods/NAME/files/...     replacement files mirroring the game directory structure
/3ds/xxl/mods/on.txt             list of active mods written by the menu
```

- Original game files are never modified: file lookups check saves first, then active mods, then base assets. Changes apply on the next level load.
- Menu styling matches XXL's own settings UI with A/B hints at the bottom. Font and green icons are read from the player's `00GLOC.KWN` (not included in the repo); non-Russian editions fall back to the system font.
- `mem=61..100` in a campaign's `mod.txt` enables low-memory mode: allocates that many MB instead of 60 and keeps textures inside the same pool, compressing mipmapped textures to ETC1/ETC1A4 and others to 16-bit, with RenderWare arena shrunk from 8 MB to 2 MB. Only needed for Cesar's Challenge; levels are pre-simplified by `tools/mods_slim.py` (invoked via `tools/mods_pack.py`, output in `build/modkit/mod-3ds`).
- Mods can exceed hard-coded engine limits. Example: the entity push-apart list (`f_004600a0`) holds 50 entries without bounds checking. The port skips excess entries while zeroing their displacement to prevent garbage values from hanging animation math.
- Crowd throttling in low-memory mode (`fast.c`): ~24 nearest figures stay active on screen. Distant enemies step once every 3–24 frames (scaled by count), integrating missed dt up to 0.25 s; off-screen distant poses update every 16 frames. Near-camera entities update every frame; if >24 are nearby, the radius shrinks. Newly spawned enemies are never skipped (uninitialized animation crashes the game). The "seen" hash table must be much larger than enemy count: Cesar's Challenge sector 3 has ~1,175 enemies, so a 2,048-slot table misclassified two-thirds every frame (2 fps → 6–7.7 fps in Azahar after fix).
- Original engine bug (`471160`): when the particle pool runs out, the linked list forms a self-cycle and hangs in `470a70`. Replaced in `fast.c` across all modes.
- Code-patching mods (character swap, right-stick camera) are not integrated yet.

```
XXL_TEST=mods bash common/win32/run.sh 10 0              # 25 file-override tests
python -X utf8 common/win32/emu.py build/xxl 14 0 mods   # same + menu/pause; shots in build/xxl/n3ds/ui_*.png
python -X utf8 common/win32/emu.py build/xxl 14 0 play   # normal player launch + final screenshot
```

## Audio

- Shared software mixer for PC and 3DS: 32,728 Hz stereo, 10 ms slices, output on 3DS via `ndsp`.
- The game decodes music and dialogue itself; the runtime receives PCM samples.
- `GetCurrentPosition` reports the write cursor equal to the play cursor (nothing mixed ahead of it). Reporting 15 ms ahead let the game overwrite playing audio, causing clicks (132 clicks in 29 s of menu → 0 after fix).
- If the game fails to supply the next half-buffer in time, the voice goes silent and waits at the boundary instead of replaying stale audio.
- Russian voiceover is toggled via the in-game language row (defaulting to Russian voice vs English voice; labels patched in memory via `langs` in `cheats.c`, file routing via `mods_find`).
- Real hardware requires `sdmc:/3ds/dspfirm.cdc` (Rosalina menu → Dump DSP firmware; not included in the repo). Without it, the game runs muted.
- Azahar does not execute `dspfirm.cdc`; `emu.py` supplies an empty dummy. `NODSP=1` tests running without it.
- 3D audio cones are unimplemented and logged if encountered.

```
python tools/rws.py FILE.RWS build/xxl/music.raw 12 32728            # extract game music for testing
cp build/xxl/music.raw build/azahar/user/sdmc/3ds/xxl/
python -X utf8 common/win32/emu.py build/xxl 25 0 sound              # 47 emulator checks
XXL_TEST=1 bash common/win32/run.sh 20 0                             # same on PC (music.raw in gamedata/asterix-xxl)
```

`tools/rws.py` also converts game music to WAV. Tests run silently (`tools/quiet.py`), comparing raw PCM samples.

| File | Contents |
|---|---|
| `gen.py` | Windows API and COM method names and arities parsed from MinGW headers |
| `rt.c`, `mem.c` | executable loader, indirect dispatch, threads, heap |
| `kernel.c`, `user.c` | files, time, threads, strings, window, messages |
| `d3d9.c`, `gfx.h` | Direct3D 9 objects and state; rendering delegated to `gfx_*.c` |
| `gfx_pica.c`, `gfx_pica.v.pica` | New 3DS citro3d renderer: texture stages, blending, depth, stencil, fog, vertex lighting |
| `test_d3d.c` | standalone renderer test suite |
| `gfx_null.c` | null renderer counting draw calls |
| `io.c` | DirectInput 8: gamepad and keyboard |
| `test_pad.c` | input test suite |
| `mods.c`, `test_mods.c` | mod file overrides |
| `plat_3ds_ui.c` | bottom-screen menu |
| `test_walk.c` | automated playthrough robot (`-DWALK` only) |
| `snd.c`, `snd.h` | DirectSound 8 and mixer: volume, pan, pitch, 3D audio, buffer notifications |
| `test_snd.c` | standalone audio test suite |
| `plat_3ds.c` | New 3DS platform layer on libctru, SD logging |
| `plat_pc.c` | PC platform layer: timing, threads, logging, crash reporting |

- Game writes go to a dedicated save directory; original files are never modified.
- Crash-safe saves (`save.c`): writes go to `FILE.tmp`; on close, the previous file becomes `FILE.bak` and the new file replaces it. `save_fix` completes interrupted saves on boot. To reset progress, delete the entire `save` folder (a single deleted file is restored from backup). Tested by `emu.py DIR 40 0 mods`.
- Sleep mode and HOME Menu pause game timers: use `plat_alive` everywhere instead of `aptMainLoop`. Tested by `CC_EXTRA=-DAUTO_NAP=9000`.
- Unimplemented Windows APIs log once and return 0.
- Device drivers and disc DRM are not emulated: device queries return failure.
