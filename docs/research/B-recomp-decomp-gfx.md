# Tooling tree: recompilation / decompilation / ports / graphics → New 3DS

> **Correction from the main session:** the claim "no Android → 3DS loaders found" is false: `so-loader-3ds`, `bc2_3ds`, and `dead-space-3ds-port` exist (see `A-android-vm-emu.md`). The `kotor-2-3ds` README was opened separately (see `C-main-notes.md`). `PS2RC` targets PSP, while 3DS versions live in the forks `gta-san-andreas-3ds-port` and `RESA-3DS`.

Snapshot date: **2026-12-24**. Public pages read only; no code or binaries were downloaded or run.

**Legend**
- **[R]** — README/page opened directly (numbers and claims belong to the authors and were not verified on hardware).
- **[S]** — search snippet / aggregator only.
- **[?]** — unchecked, from general knowledge or prompt context.
- `latest` — date of the last commit via GitHub `commits.atom`.

---

## 0. Key takeaways

1. For GameCube/Wii games with decompilations, "is it possible?" is answered in practice: New 3DS already has ports of Twilight Princess, Wind Waker, Sunshine, Galaxy, RE4, Worms 3D, and a Star Fox-like GC game (Star3D). Almost all pair **decompilation + a custom GX→PICA200 layer**.
2. **No reusable GX→PICA200 library was found.** Aurora targets D3D12/Vulkan/Metal only. Every port writes its own layer. This is the biggest tooling gap and top candidate to build first.
3. **No reusable D3D8/D3D9→citro3d layer was found either** (search returned nothing).
4. N64 has a ready stack: **N64Recomp + N64ModernRuntime + rt64-3ds**. PS1 has **PSX2CTR**.
5. For PS2, the NFS HP2 port was not done via recompilation, but by rewriting it into C function-by-function with Claude Opus 5.5 (per the author).
6. Recompilers exist for Dreamcast, PSP, Saturn, Xbox, X360, PS3, and Model 2/3, but **all target PC**; no 3DS backend appeared in the READMEs opened.
7. Android → 3DS: loaders do exist (corrected, see note above).

---

## 1. Tree by source platform

### PS1
| Tool | What it does | Status / latest | Conf. |
|---|---|---|---|
| [PSX2CTR](https://github.com/CheeserLPC/PSX2CTR) | Static recomp MIPS R3000A+GTE → C11, PAL on libctru/citro3d/ndsp, overlay lifter, stereo 3D. Game-agnostic SDK | active, 2026-12-14. New 3DS; Old 3DS on roadmap | R |
| [Tombi-Decomp](https://github.com/afsenovilla/Tombi-Decomp) | Matching decomp + native port (PC, Android, 3DS) | 2026-12-24 | R |
| ePSX-style emulators on 3DS | not researched | — | ? |

### N64 (most mature branch)
| Tool | What it does | Latest | Conf. |
|---|---|---|---|
| [N64Recomp](https://github.com/N64Recomp/N64Recomp) | MIPS → C | 2026-11-03 | R |
| [rt64-3ds](https://github.com/oneup03/rt64-3ds) | F3DEX/F3DEX2 renderer on citro3d + platform layer for N64ModernRuntime, stereo, 60 fps interpolation, `docs/porting-a-game.md` guide, host tests, Azahar automation. MIT. Games: DK64, Banjo-Kazooie, Goemon 64 (author: full speed on New 3DS) | 2026-12-24 | R |
| [OpenDSP](https://github.com/Cellenseres/OpenDSP) | Open-source DSP firmware (BSD-2), bundled in rt64-3ds | 2026-12-23 | R |
| Decomps: oot, papermario, mk64, F-Zero X, GoldenEye, Perfect Dark | source code for direct ports | — | S/R |

### GameCube / Wii
| Tool | What it does | Latest | Conf. |
|---|---|---|---|
| [decomp-toolkit (dtk)](https://github.com/encounter/decomp-toolkit) | DOL/REL analysis & splitting, disc extraction, matching builds (+ dtk-template) | 2026-11-15 | R |
| [objdiff](https://github.com/encounter/objdiff) | object file diffing | 2026-10-19 | R (active) |
| [Aurora](https://github.com/encounter/aurora) | source-level GX/PAD/DVD/CARD layer on SDL3 (Win/Linux/macOS/iOS/Android). **No PICA backend** | 2026-11-05 | R |
| [DolRecomp](https://github.com/ExpansionPak/DolRecomp) | PowerPC GC/Wii static recomp (C and LLVM backends), early Wii U support; host-side graphics/audio | 2026-10-10 | R |
| [Super-Mario-Galaxy-3DS (RobinVRL)](https://github.com/RobinVRL/Super-Mario-Galaxy-3DS) | DolRecomp + custom Wii layer on 3DS, software GX. Author: unplayable; mostly Codex | — | R |
| [gc3ds](https://github.com/Tkibbs14/gc3ds) | **not a recomp, a GC emulator on New 3DS** (JIT + PICA). Author: TP ≈34% speed in Ordon, ≈23.5% in heavy areas; "not a usable emulator" | 2026-12-19 | R |
| GX→PICA layers inside ports | [sms-3ds](https://github.com/ikevik/sms-3ds) (`gx/`, TEV compiler), [Star3D](https://github.com/EzequielLuppino/Star3D) ("Stellaris engine"), [ac-3ds](https://github.com/paaime/ac-3ds), [soa-legends-3ds](https://github.com/franadoriv/soa-legends-3ds), [custom-robo-recomp](https://github.com/alexander-clawthorne/custom-robo-recomp) (`runtime/gx.c`), CitroWaker | — | R(sms, Star3D) / S |

### PS2
| Tool | What it does | Latest | Conf. |
|---|---|---|---|
| [PS2Recomp](https://github.com/ran-j/PS2Recomp) | R5900 → C++ (MMI, VU0 macro), runtime, IOP. "Experimental" | 2026-12-22 | R |
| [PS2RC](https://github.com/SandstoneDev/PS2RC) | PS2 → **PSP** converter (not 3DS), tailored for GTA SA PAL; requires 64 MB PSP; author: translated code ~13 MB + PS2 RAM ~28 MB. Source-available | 2026-10-27 | R |
| [NFSHP2-3DS](https://github.com/Octoblimp/NFSHP2-3DS) | not a tool, but a "PS2 → 3DS" example | 2026-12-24 | R |

No universal PS2→3DS tool was found. PS2RC (PS2 on a 64 MB PSP) is a strong precedent.

### PSP
- [Nakagawa-Recomp](https://github.com/Jstar269/Nakagawa-Recomp) — PSP → **Windows x64 only**, GPL-3.0. Latest 2026-12-24. [R]
- [psprecomp](https://github.com/sp00nznet/psprecomp) — Allegrex → C toolkit. Latest 2026-11-21. [R]
- [P3P3DS](https://github.com/endercodezz/P3P3DS) — Persona 3 Portable on 3DS, "recomp", beta per PlayPorted. [S]

### Dreamcast / Naomi
- [dream-recomp](https://github.com/phobos665/dream-recomp) — SH-4 → C++, targets macOS/Win/Linux, Vulkan; 79–90% code coverage (per author), no title compiles without the dev interpreter yet. Latest 2026-10-29. [R]
- [dcrecomp](https://github.com/Bakkerrrs/dcrecomp) — SH-4 → C, DC/Naomi. [S]
- No 3DS backend found.

### Saturn
All PC-only, maturity uncertain [S]: [SaturnRecomp](https://github.com/sonsegajp/SaturnRecomp) (per description: interpreter for now, AOT incomplete), [saturn-recomp](https://github.com/callumjenkins/saturn-recomp), [satrecomp](https://github.com/tmcleroy/satrecomp), [SegaRecomp-AutoToolkits](https://github.com/Vorlain/SegaRecomp-AutoToolkits).

### Xbox / Xbox 360 / PS3
- [xboxrecomp](https://github.com/sp00nznet/xboxrecomp) — x86 XBE → C, D3D8/NV2A; hosts Win/Linux/macOS. v0.19.0, 2026-12-07. [R]
- [XenonRecomp](https://github.com/hedge-dev/XenonRecomp) — X360 → C++, **no runtime**; latest 2025-08-04 (quiet). [R]
- [ReXGlue SDK](https://github.com/rexglue/rexglue-sdk) — X360 → C++, early development; 2026-12-13. [R]
- [ps3recomp](https://github.com/sp00nznet/ps3recomp) — PS3; 2026-11-22. [R]
- For New 3DS (256 MB, ARM11), X360/PS3 looks like a dead end: PS3 has 256 MB of XDR memory alone.

### DS / 3DS / GBA / older consoles
- [gbarecomp](https://github.com/mstan/gbarecomp) — GBA ARM/Thumb → C++ (beta), 3DS not mentioned. 2026-12-22. [R]
- GBA decomps as sources: `zelda-tmc-3ds`, `emerald-3ds` (see PlayPorted), Metroid Zero Mission 3DS, Super Metroid 3DS (snesrev) — [S].
- DS: [Pokemon HGSS New3DS](https://github.com/unowncollectables/Pokemon-HeartGold-SoulSilver-New3ds) — author: overworld ~60 fps on New 3DS. [R] `ndsrecomp` status not independently verified [?].
- 3DS as source (3DS → PC/mobile): [fearkov/3dsrecomp](https://github.com/fearkov/3dsrecomp) (2026-11-24), [nathsou/3dsrecomp](https://github.com/nathsou/3dsrecomp) (2026-11-15), [any3ds](https://github.com/mohammed-hajwani/any3ds) (iOS), [albw-native](https://github.com/patrickksmdev/albw-native). Not needed for our goal. [S]

### PC x86 (DX7/8/9)
| Tool | What it does | Latest | Conf. |
|---|---|---|---|
| [XRC](https://github.com/ps4star/XRC) | x86-32 (PE/ELF/Mach-O/raw) → C; FFXIII example: 55,770 functions, playable start to finish (PC/Android). Written in Odin | 2026-12-18 | R |
| [x86-recomp-lifter](https://github.com/Plastiquewind/x86-recomp-lifter) (on [pcrecomp](https://github.com/sp00nznet/pcrecomp)) | x86 PE → C, ARM64 optimizations | 2026-12-20 / pcrecomp 12-23 | R |
| [android-port-devkit](https://github.com/Plastiquewind/android-port-devkit) | Claude Code plugin + Win32/D3D9 host (DXVK+Turnip) for Android ARM64 | 2026-12-24 | R |
| Custom engines | [sh23ds](https://github.com/ankushKun/sh23ds) (new C engine, New and Old 3DS), [mw3ds](https://github.com/3ds-conspiracy/mw3ds) (Morrowind engine from scratch, New/Old builds), [Sims3DS](https://github.com/Ryan3DSMods/Sims3DS), [WoW3DS](https://github.com/ponuno/WoW3DS) (178 MB mode), [reG2-3DS](https://github.com/reG2-project/reG2-3DS) | 2026-11/12 | R |

XRC and `x86-recomp-lifter` assume 64-bit hosts; there is no ARM11/PICA backend. Targeting 3DS requires runtime work.

### Arcade
- [model3recomp](https://github.com/sp00nznet/model3recomp) — PPC603e, alpha, 2026-10-10. [R]
- [reModel](https://github.com/asdfgasfhsn/reModel) — Model 2, native + WASM. [R]
- [daytona-arcade-recomp-naomi](https://github.com/cdmn1/daytona-arcade-recomp-naomi) [S].
- On 3DS: [samourai-64-recomp](https://github.com/nnnns75/samourai-64-recomp) (Samurai Shodown 64), [Cadillacs-Dinosaurs-Old3DS](https://github.com/Yagami-Murakami/Cadillacs-Dinosaurs-Old3DS) [S].

### Android (as source and target)
- **Source → 3DS:** `so-loader-3ds`, `bc2_3ds`, `dead-space-3ds-port` (corrected).
- Inference (unverified at the time of writing): old Android games with `armeabi` (ARMv5TE) `.so` binaries are code that ARM11 can execute without translation. Requires an ELF loader, JNI/bionic stubs, and GLES1 via NovaGL/picaGL. `armeabi-v7a` (ARMv7/NEON) will not work.
- **Android as target:** XRC, android-port-devkit, Aurora.
- PocketPort (below) supports ARM64 → C99.

### Universal 3DS toolkits
- [pocketport-anything](https://github.com/Alexispher/pocketport-anything) — ARM64/x86-64/MIPS32 → C99, Citro3D, meshoptimizer LOD. Per its author: "not a one-click converter", untested on physical 3DS (`UNVERIFIED_ON_HW`), readiness 72%. 2026-12-19. [R]

---

## 2. Decompilation and AI

### Tools
| Tool | Purpose | Latest | Conf. |
|---|---|---|---|
| [m2c](https://github.com/matt-kempster/m2c) (successor to mips2c) | asm → draft C | 2026-10-22 | R (active) |
| [splat](https://github.com/ethteck/splat) | ROM splitter (N64/PS1/PSP) | 2026-12-01 | R (active) |
| [objdiff](https://github.com/encounter/objdiff), asm-differ, [decomp-permuter](https://github.com/simonlindholm/decomp-permuter) | diffing and permutation search | 10-19 / — / 11-10 | R/? |
| decomp.me | online scratchpad | — | ? |
| [Mizuchi](https://github.com/macabeus/mizuchi) | matching pipeline: m2c + Claude + compile-check retry loop | 2026-08-17 | R |
| [game-decomp-compendium](https://github.com/madpai/game-decomp-compendium) | "memory for AI agents": ~790 projects, dead ends, 8 skills | 2026-10-08 | R |
| GhidraMCP (LaurieWired), [bethington/ghidra-mcp](https://github.com/bethington/ghidra-mcp) (200+ tools, headless), ida-pro-mcp (requires paid IDA), official Hex-Rays MCP (IDA 9.5), re-mcp (IDA+Ghidra), REA | agent ↔ disassembler | 2026 | S |

### Published results
- **Snowboard Kids 2 — 100%** matching, 17.05.2026, [Chris Lewis blog](https://blog.chrislewis.au/snowboard-kids-2-is-100-decompiled/) [R]: Claude, GLM, Codex; project ran since Sept 2024; Codex 5.5 xhigh performed best on the final 10 functions; assisted by N64 community members. **Not** a fully autonomous run.
- Klonoa (GBA), Claude Code: 51% of 663 functions by August ([source](https://gambiconf.substack.com/p/starting-a-decompilation-project)) [S].
- FPS game, 16 agents, ~600–700B tokens: 99% functions "present", 83% byte-exact ([summary](https://news.lavx.hu/article/ai-agents-decompile-fps-game-using-500-billion-tokens-achieve-83-byte-exact-match)) [S]. Having a function ≠ correct behaviour.
- Worms 3D: 17,214 functions, 85.65% instruction bytes, Codex + Claude Code ([repo](https://github.com/EstebanPdN/worms-3d-decomp)) [R].
- No unified "agent success rate" metric found: all numbers are project-specific.

---

## 3. Graphics, assets, audio, video

```
GL/GX/DX → PICA200
├─ citro3d (devkitPro) — base; latest 2023-10-28 (stable) [R]
├─ picasso — vertex/geometry shader assembler [R active]
├─ GL wrappers
│   ├─ NovaGL — GLES 1.1 → citro3d, GL_COMBINE TEV compiler; no GLSL; 2026-08-04 [R]
│   ├─ picaGL — OpenGL → PICA; latest 2020-07-14 (abandoned) [R]
│   └─ c3dgl — unconfirmed (no README at guessed URL) [?]
├─ N64 display lists → rt64-3ds [R]
├─ GX → only per-port layers (Section 1)
├─ D3D8/9 → nothing found
└─ GLES2/GLSL → PICA, general shader→TEV converter: none found
   (MojoShader not checked [?]; no Mesa PICA backend seen, not searched separately [?])
```
**Hardware fact:** there are no fragment shaders, only 6 TEV combiner stages (GC has 16 stages — see GalaxyCTR `DETAILS.md` [R]). Shaders cannot be blindly "translated"; they are rewritten by hand via combiners, multipass, or baking.

| Task | Tool | Conf. |
|---|---|---|
| ETC1/ETC1A4 textures | [tex3ds](https://github.com/devkitPro/tex3ds) (2024-10-13), [3dstex](https://github.com/JoshBlake/3dstex) | R/S |
| Mesh simplification | [meshoptimizer](https://github.com/zeux/meshoptimizer) (2026-12-13) | R |
| Audio | DSP-ADPCM via DSPADPCM; [cwavtool](https://gamebrew.org/wiki/Cwavtool_3DS); OpenDSP | S/R |
| Video | **mobipeg** — open FFmpeg fork with MobiClip encoding ([GBAtemp thread](https://gbatemp.net/posts/10919700/)); H.264 via hardware MVD (used by PuebloCTR, New 3DS only) | S/R |

---

## 4. Toolchains and debugging
| Item | Role | Conf. |
|---|---|---|
| devkitARM + [libctru](https://github.com/devkitPro/libctru) (2026-12-21) | primary path | R |
| [ctru-rs](https://github.com/rust3ds/ctru-rs) (2026-12-05) | Rust | R |
| Zig | not checked | ? |
| 3dstool/3dstools (2023-11), [Project_CTR: makerom/ctrtool](https://github.com/3DSGuy/Project_CTR) (2026-10-11), bannertool (Steveice10 repo returned no README — use mirror) | CIA packaging | R |
| [Luma3DS](https://github.com/LumaTeam/Luma3DS) (2026-12-06) — GDB stub; 3dslink — Wi-Fi upload | hardware | R/? |
| Azahar (emulator) — used for automated runs (`azahar-run.sh` in rt64-3ds); **fps does not reflect console speed** (CitroWaker explicitly warns about this) | testing | R |
| Reference source emulators: Dolphin, PCSX2, DuckStation, PPSSPP, Flycast, xemu, Xenia, RPCS3, Supermodel | reference | ? |

Port lists: [PlayPorted 3DS](https://playported.com/runs-on/3ds/) (≈40 native ports) [R], [Universal-DB](https://github.com/Universal-Team/db) (2026-12-24) [R], GBAtemp, GameBrew, r/3dshacks; awesome-3ds not checked.

---

## 5. New 3DS ports 2025–2026

### Notable existing ports
FPS figures are author claims.

| Port / repo | Technique | FPS | Memory | AI (per author) |
|---|---|---|---|---|
| [GalaxyCTR](https://github.com/Im-Monee/galaxyctr-beta) v0.25.0 (12-18) | Petari decomp + custom GX→PICA | target 30, lower in heavy zones | exceeds 96 MB mode by ~13 MB | port written by Claude Code |
| [DuskLight → Twilight Princess 3D](https://github.com/EstebanPdN/dusklight-3ds) | Dusklight + zeldaret/tp, custom renderer | 30 (v1.0 table; "v1.0 coming soon" badge; beta 03: 28 / min 17.9) | 124 MB: code ~20, heap 75 MiB, linear 29 MiB | Codex + Claude Code |
| [CitroWaker](https://github.com/AureoLightz/CitroWaker) 1.0.2 / 1.0.3b1 | SwitchWaker + Aurora, GX→PICA; game, decoder, and render on separate cores | sea 18–21, Tower of the Gods 20–28 | unspecified | "solid chunk" Codex and Claude Code |
| alternative [WW3ds](https://github.com/raidspokemon7-hue/WW3ds) v1.4 | native port | 15–25, <10 in spots | unspecified | has `AGENTS.md` |
| [PuebloCTR](https://github.com/lonelyversemaker/PuebloCTR) | CubeEvil4 (RE4 decomp), citro3d, DSP, MVD H.264 | ~25–30 | unspecified | not stated in README |
| [NFSHP2-3DS](https://github.com/Octoblimp/NFSHP2-3DS) v1.0.5 | rewritten in C from PS2 binary, verified against disc | not found | 178 MB mode | Claude Opus 5.5 "fully decompiled and ported", author tested on hardware |
| [sms-3ds](https://github.com/ikevik/sms-3ds) 0.1.3b | decomp + PC port (chasem-dev), GX→PICA, JAudio on separate core, ETC1 | 30 / 29 / 25, min ~24 | ~124 MB (per `PORTING.md` app budget) | Claude Code, co-authored commits |
| [worms-3ds](https://github.com/EstebanPdN/worms-3ds) beta-02 | own GC PAL decomp → native | ~20–25 (author page, [S]) | unspecified | Codex + Claude Code |
| [StarHaven](https://github.com/SecondaryLifer/StarHaven) 1.3.x | pmret/papermario decomp | 60 interpolated (New), ~30 (Old) | 124 MB; universal CIA 64 MB on Old | not found |

### Other notable ports
| Port | Technique | Notes |
|---|---|---|
| [Star3D](https://github.com/EzequielLuppino/Star3D) (12-22) | foxhollow + SFA-Decomp, "Stellaris engine" | 2002 GC game |
| [MKW-3DS](https://github.com/MiniBandit/MKW-3DS) (12-20) | rebuild | New: target 60, track-dependent |
| [Conker3DSRecomp](https://github.com/Raihwy3/Conker3DSRecomp) (12-17) | CBFD-Recompiled + rt64-3ds | 30/60 interp., 4-player wireless |
| [eyes-of-gold](https://github.com/Raihwy3/eyes-of-gold) (12-22) | GoldenEye decomp + PC port | AI for 3DS layer |
| [perfect-engine-launcher](https://github.com/Raihwy3/perfect-engine-launcher) (11-19) | Perfect Dark decomp | New only; mission 1 cleared |
| [sh23ds](https://github.com/ankushKun/sh23ds) (12-19) | new C engine for PC assets | **Old 3DS too** |
| [mw3ds](https://github.com/3ds-conspiracy/mw3ds) (12-14) | Morrowind engine from scratch | New and Old |
| [kotor-2-3ds](https://github.com/Lyaguf/kotor-2-3ds) (12-24) | rebuild, alpha | README failed to open [S] |
| [Sims3DS](https://github.com/Ryan3DSMods/Sims3DS), [WoW3DS](https://github.com/ponuno/WoW3DS), [reG2-3DS](https://github.com/reG2-project/reG2-3DS) | rebuild / decomp | WoW: 178 MB |
| [mario-kart-64-3ds](https://github.com/EstebanPdN/mario-kart-64-3ds), [psnap-3ds](https://github.com/xXDankeyKongXx/psnap-3ds) | decomp / N64Recomp with custom renderer | |

---

## 6. The Witcher
- No The Witcher 1/2/3 port to 3DS or Vita **was found** [S].
- `xoreos` (BioWare Aurora engine reimplementation): The Witcher is listed as a goal, but no playable handheld build was found.
- 22.12.2026 news about an unofficial Android port of Witcher 3 ([ixbt.games](https://ixbt.games/en/news/2026/12/22/a-full-fledged-the-witcher-3-in-your-pocket-an-unofficial-android-port-has-been-released-with-mod-and-frame-generation-support.html)) — not opened, unrelated to 3DS.
- Witcher 2 decomp was not searched separately.

## 7. Autonomy categories (estimate, not sourced facts)
| Cat. | Condition | Human involvement |
|---|---|---|
| A | decomp/source **and** GL/GX PC port + existing adjacent 3DS layer | agent nearly autonomous; human runs on hardware and checks visuals/audio |
| B | N64/PS1 with a ready stack (rt64-3ds, PSX2CTR) | agent autonomous up to boot; human hunts gameplay issues on hardware |
| C | GC/Wii with decomp, no layer for this specific game | long autonomous run; regular human testing |
| D | binary only (PS2, PC) | feasible (NFS HP2), but high volume and verification cost |
| E | PS3/X360, shader-heavy DX9+ PC games | only via rebuilding the game from scratch as a demake |

The bottleneck everywhere is **real hardware verification**. Without a human, only Azahar is available, and it does not show real speed.

## 8. Unchecked
`ndsrecomp`, AntiStatic toolkit, MojoShader, `c3dgl`, `asm-differ`, decomp.me, Zig, `3dslink`, citro3d profiling, awesome-3ds, memory budgets of CitroWaker/PuebloCTR/Worms.
