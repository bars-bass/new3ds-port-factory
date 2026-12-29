# Gran Turismo 4 for New 3DS

Port based on [GT4 Revisited](https://github.com/matt-pulsipher/GT4-revisited) (MIT, commit `2be85efd`, `gt3r` engine `91905059`). Copyright (c) 2026 Matthew Pulsipher and the contributors, [licence text](LICENSE-GT4-Revisited.txt).
Requires your own SCUS-97328 v1.01 disc image. Game assets live on the SD card or inside your personal CIA and are never published.

## Current status (28.12.2026)

| Stage | Status |
|---|---|
| A1. Headless PC race | done |
| A2. Hardware float toggle, `.3dsx` benchmark | works in emulator; **never run on console** |
| A3. Go/no-go on hardware numbers | awaiting console test; focus shifted to completing emulator build first |
| A4. Rendering, controls, audio, menus, saves | quick race playable in emulator; **never run on console** |

## Verified

**Disc image (PC).** All 18,419 files read and unpack with 0 errors. Image SHA-1: `11aed1c125f563fab0af8505b35349d64a774e1a`.
Volume fingerprint (`c771d885cf089765`) differs from the engine's expected release (`878407142121eb90`) because the image is single-layer (repacked). All 15 program tables match. `GT4L1.VOL` video TOC declared size was a few bytes shorter than actual size, causing rejection; fixed in `patches/gt4r.patch`.

**Reference (PC, exact float).** Out of 70 licence demos with known PS2 times, 69 matched to the millisecond (`usl0b0006`: 22.749 s on PS2 vs 22.715 s here).

**Hardware float vs exact (PC, Tsukuba, 1 lap).**

- Lap times across six cars differ by ≤1.1%; all finish.
- AI cars diverge by meters from exact reference (max 56 m, Integra in 6-car race).
- Input-playback replays (85 recordings) accumulate drift: 10 of 70 match to the millisecond and many long ones fail to finish. Demos/replays should store car poses or run in exact mode.

**Azahar emulator, New 3DS, Tsukuba, 1,200 steps.** Emulator timings do **not** reflect real console speed.

| Cars | exact: per step | hardware float: per step |
|---|---|---|
| 1 | 3.65 ms | 0.30 ms |
| 3 | 11.68 ms | 0.91 ms |
| 6 | 23.34 ms | 1.82 ms |

- Exact mode on ARM is bit-identical to PC for 1, 3, and 6 cars.
- Hardware float is bit-identical to PC for 1 car, not for 3 or 6 (cause uninvestigated).
- Race heap: 27 MB (including 8 MB disc TOC). Code size: 1.8 MB (hw float), 3.9 MB (exact).
- Opening the disc in the benchmark takes 15 s; the game itself does not need the raw ISO (see below).

## Game (Stage A4)

Quick race: 95 tracks, 722 cars, up to 5 rivals (capped by grid slots, matched by power-to-weight ratio), selectable laps and transmission, positions, lap times, track map, results, pause, records.
Instead of the raw ISO, the game reads pre-converted assets produced by `gt4head` (1.5 GB for all 722 cars and tracks, 0.7 GB packed; partial subsets work and the menu shows only installed content).

**Lossless compression (28.12.2026).** `squeeze.py` packs track and car models and environment shots (LZ4); the game unpacks them in place while loading.
All 1102 packed files were unpacked and compared byte by byte. Data: 1555 -> 737 MB, CIA: 1645 -> 781 MB.

| Emulator, loading the models | plain data | packed |
|---|---|---|
| Suzuka | 3.6 s | 2.2 s |
| Paris Rally | 5.0 s | 2.6 s |
| Ice Race (reverse) | 3.1 s | 2.1 s |

Loading is faster because less is read from the card. All menu tracks started from the full packed CIA without memory errors.
Unpacking runs at 76 MB/s in the emulator; **not measured on the console**, the game writes reading and unpacking time to `game.txt` (the `models` line).

| Test | Environment | Result |
|---|---|---|
| Converted assets vs raw ISO race | PC | bit-identical (1, 3, and 6 cars) |
| Tsukuba lap with 6 cars to finish + restart | emulator | completes, zero memory leaks |
| Menus, manual driving, pause, camera views (`keys_menu.txt`) | emulator | works |
| Engine audio vs upstream mixer (`wavcmp.py`) | PC WAV capture | loudness ±0.1 dB, fundamental pitch identical |
| 40 s race on every menu track (`phys_all.py`) | PC | 95/95 launch; `lasvegas`, `gymkhana_maze`, `gymkhana_free`, `testcourse_100m` have stopped cars at end (skidpads have 1 car and no AI line; `lasvegas` cars drive) |
| 14 diverse tracks, visuals & RAM | emulator | pass, ≥71 MB free linear RAM |
| Full CIA (embedded assets, SD folder hidden): menu, race, pause, cameras | emulator | works |
| All 95 menu tracks: screenshot & memory reviewed | emulator | zero memory errors, ≥68 MB free linear RAM, CPU ≤6.6 ms/frame (mountain haze added afterward and re-shot on 4 tracks) |
| 17 tracks with rivals after renderer update: day, night, tunnel, dirt, wet | emulator | zero memory errors |
| CIA build: menu, driving, pause, full race | emulator | works, lap 67.133 s vs 67.13 s on PC, music streams from SD |

The 15 photo-mode venues (`ss_*`) are hidden from menus. Audio has not been listened to yet. Console speed is unknown.

**Memory** (Tsukuba, 6 cars): standard heap 7 of 24 MB, 86 MB free linear RAM — even fits inside `.3dsx`'s 96 MB limit.

**Visuals.** PS2-style car lighting (ambient, diffuse, specular), body/glass environment reflections (captured every 50 m along tracks during conversion), shadows, brake lights, smoke/dust, skidmarks, headlights at night, tunnel darkening.

**Fixed rendering bugs:**
- Trees, fences, poles, and wires speckled into dots: PS2 blends alpha-below-threshold pixels without depth write, a flag the converter previously dropped.
- Sky banding: switched to dithered RGB565 instead of compression.
- Distant mountains rendered without depth or haze (bleeding through and turning black on `gymkhana_*`): now rendered as regular scenery matching the engine.

Remaining: thin road lines appear dashed at distance.

**CPU per frame** (emulator, not console): Tsukuba 1 car dropped from 9.1–12.6 ms to 4.0–5.7 ms; 6 cars across tracks take 3.8–7.4 ms, helped by direct GPU command-list submission (bypassing citro3d overhead) and updating the bottom screen at 10 Hz. GPU time is not measured by Azahar. If 60 fps is missed, the game steps cleanly to 30 fps.

**Not yet implemented:** career, licences, car purchase/tuning/painting, replays, tunnel reverb, photo mode.

| Button | Action |
|---|---|
| A / R | throttle (A only in manual transmission) |
| B / L | brake (B only in manual transmission) |
| L / R | shift down / up (manual) |
| Circle Pad or D-Pad Left/Right | steer |
| X / D-Pad Down | handbrake / reverse |
| Y / ZL | camera view / look back |
| START / SELECT | pause / autopilot |

**Next (Stage A3).** Run on real New 3DS using the full CIA or small `gt4.cia` + `/3ds/gt4`, plus `/3ds/dspfirm.cdc` for audio. The bottom screen displays FPS and physics time to guide next steps.

## How to build

```
python ports/gt4/fetch.py                 # fetch source into tools/_src and apply patches/ (untested script)
python ports/gt4/build.py pc exact        # reference binary: build/pc-exact/gt4head.exe
python ports/gt4/build.py 3ds hw          # benchmark: build/3ds-hw/gt4bench.3dsx
GT4_TRACE=used.bin gt4head ISO race tsukuba 6 1 x.trace 1200   # record needed disc blocks
python ports/gt4/pack.py ISO used.bin build/gt4.spr            # trimmed 43 MB image for SD
python ports/gt4/emu.py hw                # headless muted emulator run
python ports/gt4/build.py pc hw           # asset conversion host tool
python ports/gt4/convert_all.py ISO build/full/gt4 10   # all game data + 10 songs -> sdmc:/3ds/gt4
python ports/gt4/squeeze.py               # lossless packing: build/full -> build/small (needs the lz4 package)
python ports/gt4/build.py 3ds hw --game   # game binary: build/3ds-hw/gt4.3dsx
python ports/gt4/cia.py                   # build/gt4.cia: code only (124 MB mode), data on SD
python ports/gt4/cia.py --full            # build/gt4-full.cia: your disc data embedded and packed, 0.8 GB, personal use only
python ports/gt4/play.py 120 6 1 60       # run in emulator -> build/play.png; KEYS=script, DATA=build/small/gt4 (packed data), SWEEP=track,track, APP=build/gt4.cxi
python ports/gt4/build.py pc hw --sound [--mix]           # render race audio to WAV (upstream or custom mixer)
```

`gt4head ISO info | verify | demos us | courses | race TRACK CARS LAPS [TRACE] [STEPS]`; compare two traces with `compare.py`.

**Hardware benchmark:** copy `gt4bench.3dsx` and `gt4.spr` to `sdmc:/3ds/gt4bench/`, launch from Homebrew Launcher; outputs `result-hw.txt` and `result-exact.txt` in the same folder. Target: ≤8 ms per physics step with 6 cars.

## Design decisions

- Memory: target standard 124 MB mode; 178 MB is fallback only.
- Font: [Russo One](https://github.com/google/fonts/tree/main/ofl/russoone) (OFL), downloaded by `fetch.py`.
- No mods: none found in the Vita GT4 port.
- The full disc image exceeds 4 GB (FAT32 limit), so hardware benchmarks use a trimmed `.spr` subset.
