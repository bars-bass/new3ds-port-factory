# Mods for Asterix & Obelix XXL on New 3DS

All mods are disabled by default. Updated 25.12.2026.

**Addresses verified:** 96 of 96 byte/vtable checkpoints in `aoxxl_coop` match `GameModule.elb` from `build/AOXXL-disk` (SHA-256 `d0f26eb9…`).

## Story mods

| Mod | Story | Extras |
|---|---|---|
| [Unfair XXL 2.0](https://aogames.fandom.com/wiki/Unfair_XXL) (S.P.Q.R., 27.04.2021) | new full-game story: the village is burned, villagers are missing, trail leads to Normandy; illustrated intro slides per level | puzzles, battles, bosses, music, 4th laurel in Rome |
| [Cesar's Challenge](https://aogames.fandom.com/wiki/Cesar's_Challenge) (S.P.Q.R., 26.08.2022) | short story: Caesar kidnaps the druid to make super-soldiers; heroes storm his palace | one huge level, 14 new enemies, 24 laurels |
| Beta Rome (S.P.Q.R. / GGB, 2025) | expanded level 6 (Rome): restores 3 cut beta sectors before the 1,000-Roman battle | restored Rocket Roman enemy, 4 new/edited dialogues, levels 1–5 from base game |

No other story mods turned up in English, Russian, German, or French searches.

**Downloaded and verified (25.12.2026).** Links in [docs/links.md](../../docs/links.md). Windows Defender found zero threats; executables inside archives were neither run nor extracted. Kept locally in `build/mods-in` and never committed.

| Mod | Loads | Localization & voice |
|---|---|---|
| Roman Turtle Red | yes: PC and Azahar, level 1, no crashes, ≥29 MB free RAM. Output: `build/modkit/mod/roman-turtle-red` | unnecessary (only two shield textures) |
| Beta Rome (2025) | **yes (PC and New 3DS/Azahar):** verified level 6 (Beta Rome: 48.5k tris, 5.1 ms, 31.2 MB free linear RAM) and level 1 compatibility. Output: `build/modkit/mod/beta-rome` (`dlc=1`, 117 MB) | text + `ru-voice` + 7 new/restored spy lines via Silero v5 (`tools/beta_rome_ru.py`) |
| Unfair XXL 2.0 | **yes (PC and New 3DS/Azahar):** menus and levels 1–8 on PC; Azahar (124 MB) verified menus and levels 1, 2, 3, 6 (level 1: 82k tris, 13.2 MB free linear RAM). Output: `build/modkit/mod/unfair-xxl` (`dlc=1`) | text, 60 slides, warning, 2 credits + full `ru-voice` compatibility |
| Cesar's Challenge 1.2 | **PC: yes** (menu + full level 1, 165–242k tris, 118 MB peak); **New 3DS: full version reaches menu only** (~111–145 MB needed), **slimmed build fits:** `build/modkit/mod-3ds/cesar-challenge` (`tools/mods_slim.py`, `mem=96`, 324 MB, copy to `/3ds/xxl/mods/`). Azahar 27.12.2026: sectors 1, 3, 4 run, 89–94 MB peak of 97 MB; 14–23 fps start, 6–7.7 fps in sector 3 massive battle (~1,175 enemies). Full level and sector 3→4 transition untested. Full PC pack: `build/modkit/mod/cesar-challenge` (`dlc=1`) | text, splash, 17 credits + merchant lines from `ru-voice` |

**How the two large mods were made to load.** All three use the XXL-Editor format (`"Asterix "` header in `LVLxx.KWN` with unencrypted fields, `GamePatcher.cpp`, MIT), and Unfair XXL also uses `.KSX` instead of `.KWN`. Without modifying `GameModule.elb`, translation (`tools/x86aot/emit.py`, `common/win32/rt.c`) gained dynamic `"Asterix "` support (vanilla files take the original path), `CKMemoryManager` was moved onto shared `galloc`/`gfree` (removing the 33.2 MB cap and freeing ~17 MB in the base game), two 8-bit loop counters (`0x470780`, `0x470835`) that hung on ≥256 entries in Cesar's Challenge were fixed, and `RwImageResample` (`0x5a2670`) was accelerated on ARM11 for Unfair XXL's 960×540 slides. Build all three packs (`dlc=1`, isolated save folders `save-beta-rome`, `save-unfair-xxl`, `save-cesar-challenge`) with `python tools/mods_pack.py`.

**Translation workflow.** Mod string IDs match the base game, so base text is reused and author-modified strings are translated separately (`mods-ru/*.json`, shortened slightly for 400×240 readability). Built with `tools/mods_pics.py`, `tools/slides_ru.py`, `tools/mods_ru.py`, `tools/beta_rome_ru.py` into `build/mods-in/ru` without altering author files.

**Speech.** `tools/mods_pack.py` strips third-party multilingual `SPEECH/*` and `*LLOC*` files that previously shadowed `ru-voice`, restoring consistent voices across Unfair XXL, Cesar's Challenge, and Beta Rome.

## Built-in menu cheats/mods

Defined in `common/win32/cheats.c`. Requires no SD files; entries appear automatically in "Mods & screen", all off by default. When none are active, the game is completely untouched.

| Menu entry | Effect | Source |
|---|---|---|
| Infinite potion | magic potion never runs out | `xxl-inspector` |
| Health: invulnerable / six shields | hits deal no damage; start levels with six shields instead of three | fields from `toughness.cpp` |
| Speed: slow / fast / very fast | 0.75×, 1.5×, 2× gameplay speed; menus and cutscenes remain 1× | `xxl-inspector` |
| Cutscene fast-forward | hold L to run cutscenes at 4× speed | original |
| Hide HUD | hides health and counters | `xxl-inspector` |
| Swap hero | SELECT + Y | `xxl-inspector` |
| Bookmark | SELECT + A saves position, SELECT + B returns | teleport from `xxl-inspector` |
| Bonus rain | spawns pickups from the sky using the game's own pool | `xxl-inspector` |

**Why fast-forward instead of skip.** Aborting a cutscene drops scripted triggers (doors, music, spawns); `aoxxl_coop` works around this with extensive custom code. Fast-forwarding preserves every trigger.

**Caution with hero swap.** Breaks scripted sequences where one hero is directed by the level (e.g., Obelix gets stuck in 2-6).

**Verified.** 129 checks on PC and 135 in Azahar on a mock level, plus menu/gameplay checks on levels 3 and 6 (25.12.2026). Remaining mods are only partially verified in real levels.

For testing: place a level number in `mods/goto.txt` to warp straight there from the menu.

## Not ported

| Feature | Reason | Source |
|---|---|---|
| FOV | must be paired with sector frustum culling adjustments or screen edges clip out | `xxl-inspector` |
| Random pickups | requires code patching during translation rather than RAM tweaks | `xxl-inspector` |
| Potion combo boost & combo hints | same | `potioncombos.cpp`, `combohints.cpp` |
| Separate health, "Second Chance" | largest part of `aoxxl_coop`, requires full level testing | `individual.cpp`, `life.cpp` |
| Two-player co-op | single console lacks a second controller | `coop.cpp` |

`aoxxl_coop`, `xxl-inspector`, and `XXL-Editor` are MIT-licensed: code may be adapted with attribution. Sources live in `tools/_src`.

## Custom story

The `caesar-bet` add-on is a private fan mod. Its script and files, as well as translations of third-party mods (`mods-ru`), are excluded from the public repository.

## Saves

- The base game uses `save/`; each campaign has its own isolated folder (`save-roman-turtle-red`, `save-caesar-bet`, etc.).
- The game expects `SAVE/AOXXL.sav` to exist already (created by the PC installer), so the port creates an empty file on startup if absent (`mods_save` in `mods.c`) without touching existing saves.
- In-game prompts on console: **A** confirm, **B** cancel, stick/D-Pad selects Yes/No.
- `caesar-bet` tracks its chapter (`chapter.txt`) and chapter-start state (`state.bin`).
- Verified 25.12.2026 on PC and Azahar for base game, Turtle Red, and `caesar-bet`. Unverified on console.

## Next steps

1. Verify `caesar-bet` on real hardware: voice quality, combat difficulty, speed.
2. Test remaining built-in mods across all levels.
3. Verify full Cesar's Challenge playthrough on hardware.
4. Verify Unfair XXL campaign on hardware.
