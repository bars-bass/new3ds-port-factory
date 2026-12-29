---
name: port-3ds
description: Autonomous porting of a game to the New Nintendo 3DS, from research to installation – choosing the route, copy protection, 3DS hardware, translating x86 to C, an emulator without windows or sound, speed, button layout, building the CIA and the mandatory step "the robot plays the whole game". Use it for any new game and for changes to the finished ports in this project (asterix-xxl, asterix-xxl2, asterix-olympic, gt4, burnout3).
---
# Porting a game to the New 3DS

One skill for the whole port. This file holds the order of work and the gates between stages. The details are in the chapters; read each one before its stage:

| Chapter | When to read it |
|---|---|
| [problems.md](problems.md) | **before you start**, and on any failure: symptom, cause, fix |
| [risks.md](risks.md) | problems we have not had yet: compare with pocketport-anything at the start, before the console, before speed work and before a release |
| [recon.md](recon.md) | a new game: your copy, the engine, choosing the route, hardware documentation |
| [hardware.md](hardware.md) | before writing drawing, memory, sound or thread code; when working on speed |
| [recompile.md](recompile.md) | a Windows game without source code |
| [ps2.md](ps2.md) | the game has a PS2 disc, and on PC there is only a demo or another edition; **the program comes from a demo** (time limits; the hero's death and the end of the game close the game) |
| [ps2-code.md](ps2-code.md) | the PC program lacks a class or an enemy that the PS2 game has: translating the missing code from MIPS |
| [screen-controls.md](screen-controls.md) | **mandatory:** the whole top screen, 3DS buttons in texts and films, the direction of the second stick |
| [emutest.md](emutest.md) | after every change |
| [robot.md](robot.md) | **mandatory step** before every build you hand over |
| [source-port.md](source-port.md) | the game has an open engine or someone's port to another console |
| [artifacts.md](artifacts.md) | how to photograph every level and fix picture faults; before you say "the port is playable" |
| [landing.md](landing.md) | **a port was added or changed:** its card on the project page; forks of other people's tools |
| [sources.md](sources.md) | where the rules come from, other ports and licences |

## Working without a human

1. First write the plan of stages into `ports/<game>/README.md`. After each stage add what was done, how it was checked and what stands in the way.
2. Make reversible decisions yourself: take the usual option and write down why.
3. Every stage has a gate. If it does not pass, fix it instead of moving on.
4. One change – one check. If it did not help, remove it and add it to the table of experiments so nobody tries it twice.
5. If two attempts in a row did not help, change the method: take a log, compare with the PC, read the documentation.
6. Mark every statement: **checked** (how), **assumption** or **not checked**. "Works in the emulator" and "works on the console" are different statements.
7. Add a new cause of failure to `problems.md` at once.
8. Compare with other people's experience in the order given in [risks.md](risks.md), not only when something is already broken.
9. When a logical task (a stage, a fix, a new feature) is finished and checked, commit it at once; do not pile work up until the end. Commit only your own files and leave other people's uncommitted changes alone. Do not commit unfinished work, except before a break: then note in the README where you stopped.
10. Push a finished stage to both repositories (allowed by the owner on 27.12.2026): everything goes to the private one, including the built CIA, which may have the game inside; the public one gets no CIA, game files, personal data or unlicensed third-party code. Merging branches needs permission.
11. When a port is added or its state changes, update its card on the project page at once ([landing.md](landing.md)).
12. All `.md` files in the public repository are in English. Translate a chapter before you publish it.
13. **No obvious visual or gameplay shortcuts.** Never strip out or freeze noticeable elements of the original game just to get a quick first frame: **every physical barrier, wall, fork arrow, cone, and chicane board must be visibly rendered** (audit all scene slots and CLUT-animated textures whose static base palette has `alpha = 0`), and **world animations (people, spectators, flags, rotating signs, moving props) must actually animate** (use compact quantization, deduplication, and LZ4 instead of baking them static). Anything temporarily skipped for bring-up is an open quality blocker; dropping a visible feature due to hard console limits is allowed only after measuring and confirming with the human.
14. **Always pass ALL hardware, register, and API parameters explicitly — zero "optional" omissions.** Azahar silently forgives omitted struct fields, unset flag bits, unbound shader inputs, and skipped GPU registers, whereas real New 3DS / PICA200 hardware hangs or scrambles graphics on them (already caught on `GPU_TEXTURE_ETC1_PARAM`, `GPUREG_GEOSTAGE_CONFIG2`, trailing vertex stride padding, fixed slots for `v0..v3`, `rcp(0)` when `pos.w == 0`, `FB_FLUSH`/`INVALIDATE`, `svcFlushProcessDataCache`, `.rsf` services). Strict rule: **prefer official init helpers (`C3D_TexInitWithParams`, `C3D_DrawArrays`/`C3D_DrawElements`), and whenever building any struct, shader, GPU register sequence, or `libctru`/`citro3d` call manually, explicitly pass and set EVERY SINGLE parameter, flag, and register — even those that look optional or "default"** — verifying raw code bit-for-bit against `libcitro3d`/`libctru` disassembly and [hardware.md](hardware.md).

### Only with the human's permission

- Writing to the console or its card, except the folders already allowed.
- Downloading new files, running other people's programs and installers.
- Merging branches, rewriting history, publishing anywhere except our two repositories. Game files are never published.
- Deleting or replacing other people's files and changes.

Do not bypass disc protection. Do not use cracked copies. Run the emulator and tests without windows or sound, at most three at a time.

## Stages and gates

| No. | Stage | Gate |
|---|---|---|
| 1 | **Research.** Copy of the game, protection, engine, languages, existing reverse engineering | the route is chosen, the risks are written down, the `risks.md` table has been gone through for this game, the human has decided about the bottom screen and 3D, the copy opens without bypassing protection |
| 2 | **Hardware.** Limits of the worst scene: memory, vertices, command list | for every limit it is decided what the port does when space runs out |
| 3 | **Game code on the PC.** Translation or build, running without a picture | reaches the menu; zero translation mismatches |
| 4 | **Picture, sound, input** | the menu and the first level are visible in screenshots, not only in the log; **autonomous pre-hardware defect audit passed ([emutest.md](emutest.md))**: zero `unmapped` reads in `azahar_log.txt`, programmatic pixel check (`PIL.Image.getextrema() > 15` — no black screen in `800×240`, `400×240`, or `3D`), first-frame (`frame <= 10`) state audit + static code scan verifying **ALL hardware parameters are explicitly passed** (`GPU_TEXTURE_ETC1_PARAM` on `GPU_ETC1`, `svcFlushProcessDataCache` on all `linearAlloc` buffers without cross-core `GSPGPU_FlushDataCache` IPC, `C3D_FixedAttribSet` on all 12 slots + all shader inputs bound, `rsq`/`rcp`/`lg2` and `pos.w <= 0` guards, trailing vertex stride padding, `GPUREG_GEOSTAGE_CONFIG2=1/0`, duplicate `RenderTargetClear`, `C3D_FrameSplit(0)`, and `NULL` texture refs); **no obvious scene shortcuts**: all physical barriers/cones/fork arrows (including auxiliary scene slots and CLUT-animated palettes) are visibly rendered, and spectators/NPCs/flags/signs animate (motion verified across consecutive screenshots); the picture fills the whole top screen; **2D 800×240 wide sharpness (`gfxSetWide`, guarded against `CFG_MODEL_2DS`) and mipmaps/filtering are verified; menu, HUD, and prompt text is clearly readable** ([screen-controls.md](screen-controls.md)) |
| 5 | **First frame on the console.** As early as possible | the human has seen the frame; the log and the crash address are written |
| 6 | **Its own title in the system.** ID, full name, folder; **polished Home Menu banner & icon** (no gameplay screenshots or bare initials, publisher `New 3DS Port Factory`); **self-contained full CIA (`RomFS`)**, data compressed without loss ([problems.md](problems.md), "Compressing game data"); **shared startup splash & Wi-Fi OTA updater** (`common/updater/port_updater.c`) | works from the self-contained CIA at 124 MB (no "forwarder" shortcut with assets left on SD, unless compressed assets exceed 4 GB; every RomFS file `< 2 GiB` with normalized case; `.rsf` includes `ir:rst` and `cfg:u`; `APT_CheckNew3DS` and clean worker-join HOME exit verified); neighbouring games are untouched; `banner.png` (256×128) and `icon.png` (48×48) visually verified; startup screen credits `Ported with New 3DS Port Factory`, checks Wi-Fi updates (`docs/updates.json` or `sdmc:/3ds/port_updater.txt` LAN `tools/patch_server.py`), verifies SHA-256 and installs Luma3DS `code.bin`+`exheader.bin` patches atomically into `/luma/titles/<TID>/` (never host translated copyrighted binaries on public GitHub); packed data compared byte by byte, loading measured before and after |
| 7 | **Buttons as on Nintendo.** In menus A is yes and B is back; in a level B is jump and A is attack | every button was pressed and is visible in a screenshot, pause opens and closes; the second stick is checked on both axes in every camera view; texts, letters and films show 3DS buttons, combos from films are repeated on the bottom screen |
| 8 | **Speed.** Autonomous PICA200 budget audit in the emulator first ([hardware.md](hardware.md)), then verify on the console | Level 1 draw-call profile checked: triangle budget (`>45K` → branchless fast vertex shader `gfx_fast.v.pica`, fog-end culling only — never depth-axis `zr` culling), `C3D_ColorLogicOp(COPY)` for opaque/`ONE+ZERO` (no hardware blend RMW), active VRAM texture placement (`vramSpaceFree` actually used, ~1.2 MB reserved, `__dsb()` after direct CPU VRAM writes), native game mipmap settings preserved (never force synthetic `automip` on `O_LEVELS == 1` atlases or override `D3DTEXF_NONE` / `GPU_LINEAR`), dynamic `800×240` UI / `400×240` 3D when 3D exceeds `60K` tris; on hardware, gain is measured on the same scene |
| 9 | **The robot plays the whole game** ([robot.md](robot.md)) | no FAIL, STALL or leaks on any level; for a demo program the time limits, the hero's death and the end of the game are checked ([ps2.md](ps2.md)); open rows of `risks.md` are checked or named to the human |
| 10 | **Release.** A clean build without test keys, `xxl.elf` next to it, README, Luma OTA patch (`--luma`) and `docs/updates.json` entry | exactly the self-contained CIA being handed over was installed and started in the emulator; byte scan of `code.bin` confirms zero leaked test flags (`tour.txt`, `seq.txt`, `DRAW_DIAG`) and the expected version string; zero `unmapped` memory accesses; screenshots across ALL display modes (`800×240`, `400×240`, `3D`) visually verified for Home Menu banner/icon, non-black 3D gameplay, updater splash (`Ported with New 3DS Port Factory`), and UI text readability; future code updates ship as tiny Luma3DS patches (`code.bin` + `exheader.bin`) |
| 11 | **Console.** A human plays, we read the log afterwards | the human's confirmation is recorded with the date and build number |

Repeat stage 9 after every change that gets into the shared build: the quick run always, the full run before a release.

## What to tell the human

In plain words: what works now, what was checked and where, what was not checked. Do not promise console speed from emulator numbers.
