# Asterix & Obelix XXL (2003) for New 3DS

**Goal:** the original game, playable from start to finish without visible changes, plus optional localization and toggleable mods in the menu.

**Status (29.12.2026):** the entire game binary is translated (`11,693` functions) and compiles for ARM11 (`xxl.3dsx` — 8 MB, LZ4-compressed `xxl-small.cia` with mods — ~1,241 MB, decompressed on the fly via `tools/squeeze.py` and `common/win32/pack.c`). In Azahar (`xxl.3dsx` and installed `xxl-small.cia` in New 3DS 124 MB mode), the game passes menus, accepts gamepad and C-Stick input (including starting a new game), and loads/renders levels 1–6 with zero texture allocation failures and ~19–28 MB free linear RAM; colored ambient lighting with vertex colors computes accurately on PICA200. On PC, all `LVL000`–`LVL008` are verified. Save/load (`SAVE/AOXXL.sav`, 10,867 bytes) and atomic power-loss recovery are verified. On real hardware (26.12.2026), menus, cutscenes, level 1, and combat run. In the emulator, the automated robot completed the entire game in one run: levels 1–6, finale, and menu (`common/win32/README.md`, "Full-playthrough verification").

> **Important:** the working `gamedata/asterix-xxl/disc/GameModule.elb` (and its copy in `build/AOXXL-disk/DATA/GameModule.elb`) is verified and boots — **do not modify, overwrite, or replace it** so the build does not break.

## Copy protection

After loading menus, `411aa0` checks for the `hwpsgt` driver (TAGES DRM). Without it, the game displays "An installation Error occured" and exits. Similar checks exist at `4044b0`, `404b20`, and `40c150`. In that image the entry point was redirected to a stub loading a packed `revolt.dll`, while original code starts at `60ABCE`.

`revolt.dll` only fakes driver responses inside `404b20` and `40c150`. The check in `411aa0` runs earlier and demands the real driver, so the stub does not clear it and is not used by the port.

`LVLxx.KWN` headers are also obfuscated by DRM and are not reconstructed. Sector files `STRxx_yy.KWN` are unencrypted: `tools/kwn.py` parses them completely, and [level-view](../../common/level-view/README.md) renders Gaul on New 3DS.

DRM is not bypassed and the driver is not emulated. Continuing requires a DRM-free copy of the game (another disc or reissue; digital stores only carry Romastered, which is a different binary). Checking a copy is simple: its binary must not contain the string `IDR_RCP`, and `run.sh` should proceed past the menu.

## Architecture

No custom engine is written from scratch. The original x86 binary is statically translated to C at build time and compiled for ARM11 (inspired by Diablo II on New 3DS, [3ds-d2](https://github.com/exsilium/3ds-d2)). Game logic, levels, enemies, camera, and cutscenes remain original.

| Layer | Solution |
|---|---|
| Game code | custom translator [x86aot](../../tools/x86aot/README.md) (`3ds-d2` requires a relocation table, which XXL lacks); function map aided by `aoxxl_coop` |
| RenderWare, Direct3D 9 | D3D9 calls mapped directly to PICA200 via `common/win32/gfx_pica.c` |
| Windows APIs, input, audio | custom Win32 layer in `common/win32` (inspired by WinVita / 3ds-d2) |
| Hot bottlenecks | rewritten in C one function at a time and verified against the original |
| Memory | PC required 64 MB; New 3DS provides 124 MB |

## Milestones

1. **Game copy.** Identify edition, extract function and import lists.
2. **Code translation.** Entire binary translates and compiles cleanly.
3. **Boot to menu** in emulator, first headless, then rendered.
4. **Level 1 (Gaul)** start to finish; first hardware benchmark.
5. **Performance:** target 30 fps in Roman crowds.
6. **All levels**, finale, and saves.
7. **Localization**, mods, and bonus content.

Main risks: translated code speed during large battles and intercepting statically linked RenderWare routines.

Visual reference checklist: [reference.md](reference.md).

## Game copy

Akella disc image `AOXXL.iso` (443,258,880 bytes, mastered 05.08.2008). Unpacking without running the installer:

```bash
python tools/iso.py ../AOXXL.iso DIR                                # disc files
python tools/iscab.py DIR/SETUP/data1.hdr gamedata/asterix-xxl/game # game data with MD5 check
```

- **Code is unencrypted**, `.text` section is 2.2 MB.
- The `aoxxl_coop` function map was built from another binary (MD5 `6953fb19…`) yet aligns well: 291 of 295 functions start at identical addresses and all 18 vtables match. Function bodies not fully diffed.
- File verification: 845 matched; 4 installer-only files differed and are unused by the game.
- **Second copy (`build/AOXXL-disk`, 24.12.2026):** 74 disc files repacked into `build/AOXXL-new.iso` (443,734,016 bytes, SHA-256 `817a0cab…`). All 845 game files match MD5 byte-for-byte. The earlier image was retired because Windows Defender flagged its `GameModule.elb`.

## Gaul cave hang and languages (27.12.2026)

- On real hardware the game hung entering sector 2. Root cause: vertex buffers from previous models were freed while the GPU was still drawing the previous frame. Fixed in patch 012 (pending hardware confirmation; Azahar renders instantaneously and hid this bug).
- The translator had split three XXL 1 functions (`4b0720`, `50fe20`, `53ff10`). Corrected versions live in `fix.c` (`split_fix.py`), also in patch 012.
- On the Akella disc, all five language files are byte-identical (Russian text only). Other text languages require a European disc. Voices are selectable between Russian and English.

## Russian localization

- **Text and subtitles:** present and complete in Russian (stored with Latin code points remapped in the bitmap font). Reader: `python tools/akella_text.py gamedata/asterix-xxl/game/00GLOC.KWN`.
- **Voices in this release are English.** Confirmed via speech recognition on 24 level-1 lines. All five `SPEECH/0…4` folders are byte-identical.
- **Russian voiceover mod (24.12.2026):** 396 lines, 301 unique clips, 14 distinct voices. No official Russian dub for XXL 1 was found.
- **Voice switching** uses the in-game language selector: Russian voice (default) or English voice, with Russian text in both cases.
- Lines are decoded by `tools/rws2wav.py` (IMA ADPCM, 44.1 kHz mono) and repacked by `tools/speech_pack.py`.
- Later games had Russian dubs (e.g., Alexander Gruzdev voiced Obelix in XXL 2 and XXL 3 per dubbing wikis).

### Building the voiceover mod

Original actors' voices are not cloned: stock Silero `v5_cis_base` (MIT licence) speakers are used. Casting is defined in [voice-cast.json](voice-cast.json).

```bash
G=gamedata/asterix-xxl/game; V="tools/_venv_voice/Scripts/python -X utf8"
$V tools/speech_map.py $G build/voice/lines.json                 # audio line ↔ subtitle
$V tools/voice.py $G build/voice/lines.json ports/asterix-xxl/voice-cast.json build/voice/ru
$V tools/voice_mod.py $G build/voice/lines.json build/voice/ru build/voice/mod/ru-voice
```

Copy `ru-voice` (60 MB) into `/3ds/xxl/mods/` and enable it in the Mods menu under "Voices". Built from your own game copy, so not included in the repo.

Line `2-08-01` verified: in the original game the English voice says "Try again if you want to win your prize" while subtitle 402 says to return after collecting all Roman helmets; the Russian TTS reads the subtitle.

Verified: clip ordering matches subtitles (all original lines recognized), synthesized lines achieve ~95% ASR accuracy, repacking preserves headers/sizes, and toggling works on PC and emulator.

## Cutscenes

The game has no video files. Cutscenes are rendered in-engine via `CKCinematicScene`, `CKSrvCinematic`, and 18 block types (camera, animation, audio, lightning, sky). Because this code is translated alongside the rest of the binary, no video decoder is needed.

Differential testing (`tools/x86aot/diff.py`, 24.12.2026): 431 cutscene functions, 396 matched with zero divergences (35 crashed on random inputs in the original too). All 40 direct Windows calls exist in the runtime.

## Stereoscopic 3D

Depth controlled by the console's 3D slider; at 0 the image matches 2D pixel-for-pixel. Details: [common/win32](../../common/win32/README.md#stereoscopic-3d).

## Mods (all disabled by default)

| Mod | Source | On 3DS |
|---|---|---|
| Instant character swap | `aoxxl_coop` | yes |
| Separate health, "Second Chance", revive | `aoxxl_coop` | yes |
| More Romans | `aoxxl_coop` | yes, impacts performance |
| Twister merge, combo potion | `aoxxl_coop` | yes |
| Hints, cutscene skip | `aoxxl_coop` (MIT) | yes |
| Hero teleport, game speed, level/sector warp | [xxl-inspector](https://github.com/AdrienTD/xxl-inspector) (MIT) | yes, ported features |
| Infinite potion, right-stick camera, FOV | [Quality of Life Patch](https://www.speedrun.com/aoxxl/resources/gvmu0) (AdrienTD; `d3d9.dll` incompatible, features reimplemented) | yes, C-Stick |
| Co-op | `aoxxl_coop` | local wireless between two consoles only, after main game |
| Custom models, squads, levels | XXL Editor | folders on SD |

## Extra content

- **[Unfair XXL](https://aogames.fandom.com/wiki/Unfair_XXL)** (S.P.Q.R., assisted by AdrienTD; v2.0 & v2.2): full-game fan overhaul with new story, puzzles, tougher bosses, extra Rome laurel, huge Roman battles. Top candidate for a second campaign.
- **[Cesar's Challenge](https://aogames.fandom.com/wiki/Cesar's_Challenge)** (S.P.Q.R., 26.08.2022, built in XXL Editor): one massive multi-sector level with all base enemies + 14 new ones, 24 laurels, and a secret zone.
- **Packaging both mods:** both ship standalone with base game files; the port uses only modified `.KWN` and `.RWS` files as a mod folder without third-party executables or DLLs.
- **[Roman Turtle Red](https://gamebanana.com/mods/253523)** (v0.1): Roman turtle skin; the only XXL mod on GameBanana, useful for testing texture overrides.
- **Other speedrun.com tools:** Intro Cutsceneless Patch + practice saves (Baku), Cheat Tool (hesopesomeso), XInput 64-Bit Patch (Marty64). PC binaries do not run on 3DS; features can be reimplemented natively.
- Unused lines exist in Romastered (documented on the XXL Editor wiki).
- **Early builds** ([TCRF](https://tcrf.net/Prerelease:Asterix_%26_Obelix_XXL_(PlayStation_2,_Windows,_GameCube))): 2001 demo/trailer scenes exist only in screenshots/videos, not downloadable files.
- **Dogmatix:** modding makes him playable, though he cannot damage enemies. Candidate for the mods menu.
- **Music:** two unreleased tracks on the composer's site are copyrighted and excluded from the repository.
- Main TCRF unused-content page remained unread due to anti-bot protection.
