# A. Porting paths to New 3DS via Android, mobile platforms, VMs/runtimes, and emulators

Snapshot: 2026-12-24. Public pages and source code read only; nothing was executed.

**Confidence markers:** [O] — page/repository opened; [S] — search snippet only; [H] — inference or general knowledge, unverified.
Performance numbers come from the respective authors and were not measured here. Dates reflect the latest commit unless noted otherwise.

## 0. Key takeaways

1. **An Android `.so` loader for 3DS already exists**, and a real Dead Space Mobile port is running on a real New 3DS with it (currently ~1 frame per 5 seconds).
2. **Emulators and translators on the console itself have moved past "retro":** Diablo II (x86, Box86→ARMv6), experimental GameCube emulators, bare-metal Android 2.0 and iOS 4.2.1.
3. **Azahar exposes an RPC interface with screenshots, input, savestates, and performance stats** — the foundation for an autonomous "build → run → verify" loop.

## 1. Android native loaders

| Project | What it does | Status / date | Conf. |
|---|---|---|---|
| [efimandreev0/so-loader-3ds](https://github.com/efimandreev0/so-loader-3ds) | Dynamic linker for ARMv6 `.so` libraries (adapted from Vita `so_util`). Only `so_util` + `abi_bridge`, no FalsoJNI | 2026-07-14, early/raw | [O] |
| [efimandreev0/bc2_3ds](https://github.com/efimandreev0/bc2_3ds) | Battlefield: Bad Company 2 (Android **ARMv6** `libbc2.so`) → libctru/NovaGL. New 3DS only: library takes >45 MiB. Audio stubbed, no networking | 2026-07-15, no releases visible; playability unconfirmed in README | [O] |
| [IvaYar/dead-space-3ds-port](https://github.com/IvaYar/dead-space-3ds-port) | Dead Space Mobile: original ARM32 engine + custom Bionic/JNI layer, GLES 1.x → Citro3D | 2026-11-08, WIP, no playable release | [O] |
| [efimandreev0/NovaGL](https://github.com/efimandreev0/NovaGL) | OpenGL ES 1.1 → Citro3D (TEV, lighting, FBO, stereo). No GLSL support | 2026-08-04 | [O] |
| [devilAPI/ios3ds](https://github.com/devilAPI/ios3ds) | Native iOS 4.2.1 on 3DS (OS, not a game loader). Claims 2D UI on PICA200, audio, Wi-Fi | 2026-12-21 | [O] |
| [Octoblimp/Android-Eclair-3DS](https://github.com/Octoblimp/Android-Eclair-3DS) | Bare-metal Android 2.0 (Eclair) on New 3DS XL via linux-3ds | Alpha 1, 2026-10-02 | [O] |
| TheOfficialFloW / Rinnegatamante / v-atamanenko (Vita) | Code donors: `so_util`, `FalsoJNI`, dozens of ports | active/archived | [O] |
| Switch `*_nx`, PortMaster | Not checked separately. GitHub search found no FalsoJNI port for 3DS | — | unchecked |

### Dead Space: ABI, executable memory, performance
- The repo README mentions "original ARM32 game library" without naming the APK folder directly (via grep). In logs the engine receives `GetProcessorArchitecture = armeabi` [O], and the Vita port of the same game loads `lib/armeabi/libEAMGameDeadSpace.so` [O]. Conclusion: `armeabi` [H, high confidence].
- Executable memory: repo docs describe `svcControlProcessMemory` on Luma3DS (RX), `svcQueryProcessMemory` verification, D-cache flush, and I-cache invalidation. It also states that **Azahar does not implement `svcControlProcessMemory`** and takes an `emulator (RX not tested)` branch [O, author claim].
- HW05: ~75 minutes on hardware, menus and splash screens; gameplay on hardware not shown. Reached Chapter I in Azahar. Hardware speed ~1 frame / 5 s (author's informal note).
- Memory: HANDOFF notes boot issues with `SystemModeExt 178MB` and a move to the 124 MB profile; port demanded 172 MiB in the problematic build [O].

### `armeabi` on ARMv6K
- ARMv5TE/ARMv6 + Thumb-1 execute natively; **`armeabi-v7a` does not** (Thumb-2, ARMv7) [H]. So APKs with the legacy `lib/armeabi` folder are required.
- ABI: Android uses softfp, devkitARM uses hardfp. Solved via `__attribute__((pcs("aapcs")))` on every imported float function (`BC2_SOFTFP` in `abi_bridge.h`) [O].
- `so_util` sets RWX via `svcControlProcessMemory` [O]. Requires Luma3DS.
- Risks [H]: `armeabi` code computes floats in software (slow; intercepting libgcc helpers onto VFP helps); possible calls to Linux kuser helpers (`0xffff0fxx`) and TLS/pthread mismatches. Not covered in the `so-loader` README.

### 3D games with plain `armeabi` (candidates)
ABI source: Vita port READMEs [O]. "GLES1" is inferred from import tables in their sources (fixed-function present, no `glShaderSource`) — heuristic [H].

| Game | Library | Graphics | New 3DS outlook |
|---|---|---|---|
| Dead Space Mobile | `armeabi` (`libEAMGameDeadSpace.so`) | GLES1 | already being ported |
| Battlefield: BC2 | ARMv6 `libbc2.so` | GLES1 | loader exists |
| Final Fantasy IV: The After Years | `libff4a.so` in `armeabi` (older builds) or `v7a` | GLES1 | good candidate (use older APK) |
| ffd-vita (Final Fantasy Dimensions by name [H]) | `armeabi` `libjniproxy.so` | GLES1 | candidate |
| Mass Effect Infiltrator | `armeabi` `libMassEffect.so` | shaders in imports | only if a GLES1 path exists |
| Galaxy on Fire 2 | `armeabi` `libgof2.so` | shaders in imports | same |
| Anomaly 2, Sleepwalker's Journey | `armeabi` `libAndroidGame.so` | Anomaly 2 translates shaders | unlikely |

Vita ports reserve 192–320 MB heap (Dead Space: 250 MB) — this is the main barrier, though some headroom is conservative.
Not suitable: `v7a`-only (Max Payne — `libMaxPayne.so` v7a [S], Modern Combat 3 — v7a [O]), `arm64`-only, Unity, libGDX.
Candidate filter: [Android2Vita-Candidate-Ports-List](https://github.com/Rinnegatamante/Android2Vita-Candidate-Ports-List): `armeabi` + GLES1 + no `fmodex` [O].

Reverse direction (not targeting 3DS, to avoid confusion): Pocket Native, Junepo9/3ds-port-android — 3DS games on Android [S/O].

## 2. VMs and scripting runtimes

| Technology | Project | Details | Date | Conf. |
|---|---|---|---|---|
| GameMaker | [Butterscotch](https://github.com/ButterscotchRunner/Butterscotch) | open GameMaker bytecode runner (VM builds; native YYC builds do not apply), supports 3DS | 2026-12-20 | [O] |
| GameMaker | [Cinnamon](https://github.com/Project-Sunshine-Native/cinnamon-runner) | 3DS/Wii fork, WAD 8–17; native scripts for Undertale, Deltarune ch. 1–5. Undertale 30 fps per author [S] | 2026-12-24 | [O] |
| GameMaker (toolchain) | [E20C1/cinnamon-3ds-toolchain](https://github.com/E20C1/cinnamon-3ds-toolchain) | asset preprocessing, CIA packaging | — | [O] |
| Godot 4 | [EvilNeboa/godot-3ds](https://github.com/EvilNeboa/godot-3ds) | 3DS platform, editor export, branches 4.8/4.9-dev; author notes heavy AI involvement. Hardware quality unverified | 2026-12-20 | [O] |
| Godot 4.3 | [wokeyfrokey/3DGodotS](https://github.com/wokeyfrokey/3DGodotS) | GDScript loads, **renderer broken**, audio muted | 2026-12-19 | [O] |
| C#/.NET | [saiitanaa/ReSharp3DS](https://github.com/saiitanaa/ReSharp3DS) (and HadriX69/ReSharp3DS) | nanoCLR; not Mono — Unity/XNA games will not run without rewriting [H] | 2026-10-21 | [O] |
| XNA/MonoGame | [MonoGame-Homebrew-Toolkit](https://github.com/Memorix101/MonoGame-Homebrew-Toolkit) | C# → IL2C → C. Targets PC/Web/DC/Wii/Xbox/PSP/SDL2; **3DS not listed**, but the strongest candidate for adding a backend [H] | 2026-12-12 | [O] |
| Unity | official New 3DS export in older versions | no homebrew path; discussions revolve around unofficial licences/cracks — legally risky. No IL2CPP/Mono port found | — | [S] |
| Unity (related) | [UnityDowngradingTools](https://github.com/efimandreev0/UnityDowngradingTools) | downgrades decompilations to 2018.2 — **for Vita**, not 3DS | 2026-05-22 | [O] |
| Lua / LÖVE | [LÖVE Potion](https://github.com/lovebrew/lovepotion) | LÖVE on 3DS | 2026-04-26 | [O] |
| Lua | [lpp-3ds](https://github.com/Rinnegatamante/lpp-3ds) | Lua Player Plus | repo alive | [O, ls-remote only] |
| Ren'Py | [rpy2iiids](https://brian-starfox.itch.io/renpy-to-3ds) | converter to LÖVE Potion, not Ren'Py itself; in development. No native Ren'Py | 2026-12 | [O] |
| Scratch | [Scratch Everywhere!](https://github.com/ScratchEverywhere/ScratchEverywhere) | Scratch 3 in C++, WIP | 2026-12-24 | [O] |
| Flash | [spidychoipro/ruffle-3ds](https://github.com/spidychoipro/ruffle-3ds) | Citro3D + software fallback; no audio, video, or saves | 2026-12-08 | [O] |
| Flash | [Terpsichord/ruffle-3ds](https://github.com/Terpsichord/ruffle-3ds) | early fork | 2026-04-20 | [O] |
| J2ME | [Panama](https://github.com/FantasticDima/Panama) (Nano Java), [NanoJava 3D](https://github.com/littleHatter/NanoJava-3D) (M3G/Mascot, exp.), [JGL](https://github.com/Lamine10x/JGL) (~85% per author), [VirtualPhone](https://github.com/Faefolk333/virtualphone) (MIDI, Micro3D), RetroArch SquirrelJME | **surge of activity in Nov–Dec 2026** | 2026-11/12 | [O] (SquirrelJME — [O] in recipes) |
| Android Dalvik | only inside Android-Eclair-3DS | full Java SE/JVM not searched separately | — | — |
| JavaScript | search found no usable game runtime (brief check) | — | — | [S] |

**Java Witcher:** *The Witcher: Crimson Trail* (*Wiedźmin: Krwawy Szlak*, 2007, Breakpoint/Hands-On, 2D platformer, <0.5 MB) [S]. It is J2ME, so it runs in Panama/JGL/VirtualPhone without porting (specific JAR compatibility untested). JAR resolution/version not found. This is emulation of a 2D spin-off, not a Witcher 1–3 port.

## 3. Emulators on New 3DS

| System | Best option found | Notes | Conf. |
|---|---|---|---|
| N64 | [DaedalusX64-3DS](https://github.com/masterfeizz/DaedalusX64-3DS) | last release 2022-10; stalled. Native recompilations are better for individual games | [O] |
| PS1 | RetroArch `pcsx_rearmed` | in 3DS recipes; no recent benchmarks found | [O] |
| GameCube/Wii | [Dolphin3DS](https://github.com/adh64/Dolphin3DS) | real Dolphin with PPC→ARM11 JIT, releases exist; no speed figures extracted from README. **Updated 2026-12-24** | [O] |
| GameCube | [gc3ds](https://github.com/Tkibbs14/gc3ds) | research project; Twilight Princess ~23–37% speed (author benchmarks, Oct 2026) | [O] |
| PSP | [abudndle/psp3ds](https://github.com/abudndle/psp3ds) | does not boot commercial games | [S] |
| Saturn, Dreamcast | **none found** (including libretro 3DS recipes) | dead end | [S/O] |
| DS | TWiLight Menu++ / nds-bootstrap (native hardware mode, not emulation) | not re-verified in this pass | [H] |
| GBA | open_agb_firm (hardware), RetroArch mgba/gpsp | open_agb_firm not re-verified | [H/O] |
| DOS | RetroArch `dosbox_svn` | no 3DS port with ARM dynarec found; Fallout ~9 fps per old report [S] | [O/S] |
| Win9x | Windows 95 in DOSBox (2016 demo) | impractical | [S] |
| Amiga / C64 / PC-98 | uae3DS; VICE, np2kai (RetroArch) | | [S/O] |
| Arcade | RetroArch `fbneo`, `mame2000/2003/2003_plus` | | [O] |
| Other libretro | `scummvm` not in recipes — standalone ScummVM 3DS build exists [H]; `prboom`, `tyrquake`, `ecwolf`, `vitaquake2`, `nxengine` present | | [O] |
| Streaming | [moonlight-N3DS](https://github.com/zoeyjodon/moonlight-N3DS) | Sunshine/GameStream, hardware decoder on New 3DS; 2026-03-18. "Impossible" games work, but it is not a port | [O] |

## 4. PC 3DS emulators for autotests

- **[Azahar](https://github.com/azahar-emu/azahar)** — stable 2127.1.1 (Dec 2026), 2128.0 Alpha 1 exists [O].
  - Settings: `is_new_3ds`, `cpu_clock_percentage` (5–400), `use_gdbstub`, `enable_rpc_server` (`settings.h`) [O].
  - RPC in tag 2127.1.1: `ReadMemory, WriteMemory, ProcessList, SetGetProcess, TakeScreenshot, ReadScreenshot, GetPerfStats, SetFreeCam, SaveState, LoadState, SetInput` [O]. The old `dist/scripting/citra.py` client is gone — writing a custom Python client is straightforward.
  - Has a libretro core (`src/citra_libretro`) → can be driven from a custom headless frontend [H]. Standalone headless mode was not checked.
  - **Limitations:** timing does not match real hardware (projects explicitly state Azahar numbers are not hardware proof); `svcControlProcessMemory` is unimplemented (per Dead Space) — RX permissions and cache coherence can only be verified on a console.
  - `exsilium/3ds-d2` and `ruffle-3ds` use Azahar as a test harness; `3ds-d2` also sends console crash reports to Sentry — a working pattern for hardware telemetry [O].
- **[Panda3DS](https://github.com/wheremyfoodat/Panda3DS)** — Lua scripting, early stage, lower compatibility; tag v0.9 [O]. New 3DS mode/GDB unchecked.
- Mandarine, Tanuki3DS — not investigated.

## 5. x86 / Windows

| Project | Description | Date | Conf. |
|---|---|---|---|
| [exsilium/3ds-d2](https://github.com/exsilium/3ds-d2) | Unmodified Diablo II LoD 1.14d `Game.exe` on New 3DS: ARMv6 port of Box86 dynarec (or AOT), custom WinAPI, native hot rendering routines. Playable: Act II cleared (v0.5.0) | 2026-11-26 | [O] |
| [Franckrst/WinVita](https://github.com/Franckrst/WinVita) | x86 (PE32)→ARM engine for Vita, basis of the CPU side of `3ds-d2`; ports include StarCraft, Micro Racers on Vita | — | [S] + `.gitmodules` [O] |
| [cero37/d2decomped](https://github.com/cero37/d2decomped) "Sanctuary Pocket" | not emulation, a rewritten D2 engine for New 3DS | 2026-11-17 | [O] |
| General Wine-like layer, winevdm, out-of-the-box Box86 for 3DS | **none found** | — | [S] |

## 6. Autonomy assessment (estimate, [H])

- **High autonomy:** GameMaker (Cinnamon/Butterscotch), J2ME, LÖVE/Lua, Scratch — launch and verify in Azahar via RPC; human needed for final hardware check.
- **Medium:** Android `armeabi` + GLES1 (missing-import → crash → fix loop automates well, but RX/cache, memory, and speed require real hardware).
- **Low:** x86 dynarec, shader-heavy ports, Godot renderer, GameCube.
- For The Witcher: only the J2ME spin-off is realistic without porting. This snapshot provides no path for Witcher 1–3.

## 7. Dead ends and unchecked areas

- Missing: FalsoJNI for 3DS; Saturn/Dreamcast/playable PSP; Unity/IL2CPP/Mono runtime; FNA; native Ren'Py; Wine layer.
- Unchecked: Switch `*_nx`, PortMaster, DS/GBA tooling, individual ScummVM and MAME releases, Mandarine, current Luma3DS RWX behaviour in release notes, full list of `armeabi` games (requires inspecting APKs directly).
- GameTechWiki returned 403; GameBrew is outdated in places.
