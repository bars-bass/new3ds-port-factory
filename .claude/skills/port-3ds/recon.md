# Research before a port

Before estimating, read the [list of past problems](problems.md): copy of the game, GPU, memory, sound, installation. Put every row that concerns the new game into the risks.

1. **Copy of the game.** The path stands in `factory/permissions.json` (`copies`); do not search the computer for others. The name of the executable and of the data tell which edition it is. Without a copy do everything that needs none (requirements, open code, licences, a build of open code), then the job waits.
2. **Requirements of the original.** PCGamingWiki: memory, CPU, engine, languages, protection, editions. On a New 3DS a game gets 124 MB (178 MB is unstable). Look at the "audio" and "subtitles" columns with your own eyes: the icons disappear from the page text.
   Count mods separately: a large mod may ask for twice as much memory as the game itself.
3. **What is already reverse engineered.** GitHub: decompilations, level editors and **mods**. A large mod often contains a map of the game's functions. Check `docs/`, `ghidra_scripts/` and the licence.
4. **Order of routes**, best first:
   1. a ready runtime (GameMaker, LÖVE, Java, ScummVM);
   2. a finished decompilation or an open engine;
   3. translating the machine code at build time, graphics through a native layer;
   4. a new engine on the game's data. The game will differ, so this is the last route; it makes one place, not the whole game, and the README says so.
5. **"Port" means the original without changes.** Do not add your own levels, enemies or rules.
6. **Other games of the series.** Check whether the engine is the same and whether there is an x86 PC edition. A PS2 program is not translated as a whole (it has another CPU), but levels, textures and sound from a PS2 disc are usable if there is a PC program of this game, even a demo: [ps2.md](ps2.md).
7. Write the conclusion into `ports/<game>/README.md`: the route, stages, risks, what is not checked.

**A program from a demo:** put its time limits and cut parts (menu, bosses) into the risks at once: see the end of [ps2.md](ps2.md).

## Comparing with the hardware documentation

**Mandatory in every port.** Before writing code for the GPU, sound, memory or program start, find the device documentation and read the chapters about hardware limits and errors. The emulator forgives a lot, and "works in the emulator" does not mean "works on the console".

- 3DS GPU: GBATEK, [3DS GPU Pitfalls](https://problemkaputt.de/gbatek-3ds-gpu-pitfalls.htm); the other chapters are in [3DS Video](https://problemkaputt.de/gbatek-3ds-video.htm). The second source is 3dbrew, but it rejects automated requests.
- Libraries: the sources of libctru and citro3d, the [picasso](https://github.com/devkitPro/picasso/blob/master/Manual.md) manual.
- For another device, first find a similar reference and record the link in `docs/links.md`.
- Mark every rule the code depends on next to the code: what the hardware requires and how it is known.
- Call a guess without a source a guess, and check it on the console.
- Calculate hardware limits for the worst scene, not for the first level: the size of the GPU command list, memory for the frame's vertices, free memory. For each limit decide in advance what the port does when space runs out: skip the excess, not crash.
- Run on the console early: as soon as the first frame appears, not at the end of the port.

## Checking a PC copy

- Disc image: `tools/iso.py`. 7-Zip may take the disc for a nested CHM. InstallShield 6: `tools/iscab.py`, do not run the installer.
- Is the code encrypted: `.text` entropy of about 6.5 and a readable import list mean open code; about 8 means packed.
- Does someone else's function map fit another build: check that the addresses fall on function boundaries and compare with random addresses.
- Voice language: decode some lines and pass them through the offline recognition in Windows (`System.Speech`, en-US). Identical language folders show up by MD5.
