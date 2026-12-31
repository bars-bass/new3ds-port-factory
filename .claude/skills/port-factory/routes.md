# Stage 1: what is known, and which ways exist

`start` has asked Wikidata, the game's Steam page and Port Radar. Check what they say; they mix editions up. Correct it with a source:

```bash
python tools/factory.py facts JOB --drop gba --source https://...            # a different game with the same name
python tools/factory.py facts JOB --from ps2,xbox --year 2004 --engine RenderWare --source https://...
python tools/factory.py plan JOB                                             # compare the routes with the new facts
```

## Notes the gate asks for

Write a short text with at least two https links and hand it in as `notes`. Answer these; "not found, looked at ..." is an answer:

1. Which editions exist, and which is the lightest? An edition for a weak machine is worth more than the newest one.
2. Engine, language, graphics interface. Is the engine open, or is there an open rewrite of it (not one made from leaked code)?
3. Has somebody decompiled, recompiled or ported it? How far, with which licence?
4. File formats: is there a tool that opens them?
5. Protection: which edition is free of it? (Disc protection, packed programs, console encryption.)
6. The heaviest place, as far as published material tells.
7. What failed for others.

## Kinds of routes

The way is a chain: game, code, machine. Everything left of "code" depends on the source, everything right of it on the target pack. Any source can therefore go to any target.

| Action | Take it when | What it costs |
|---|---|---|
| `source` | open code of this very game, or an open port of it | least. The rest is the target's work |
| `engine` | an open engine reads the game's files | small; the game's own additions may be missing |
| `done` | a finished edition for a close machine | nothing for the step itself; if it is closed you learn from it, no more |
| `recompile` | the program can be read and a translator for its processor exists | middle. Graphics, sound and system calls are written anew |
| `wrap` | the target can run the library or the program as it is (phone libraries on a console) | small when it fits, impossible when it does not |
| `decompile` | nothing else, and the program is small | most, by hand |
| `example` | another game with the same engine went this way with open code | by hand; the hard questions are answered |
| `rebuild` | nothing leads there, or the machine is far too weak | one place anew in an open engine, from the person's own files |

## By source machine

| Source | Usual way | Watch for |
|---|---|---|
| Windows, x86 32-bit | [recompile.md](../port-3ds/recompile.md), `tools/x86aot` | packed programs, code that writes itself, floating point control word |
| Windows, 64-bit | open code or an older edition; else a place made anew | size, graphics shaders |
| DOS | open engine, or translation of 16/32-bit code | direct hardware access |
| PlayStation 2 | [ps2.md](../port-3ds/ps2.md), [ps2-code.md](../port-3ds/ps2-code.md) | vector units, graphics written straight to the chip |
| Nintendo 64, PlayStation, GameCube, Dreamcast, Xbox | decompilation projects and recompilers from Port Radar | microcode, byte order, fixed point |
| Switch, PS3, Xbox 360 and newer | an edition for a weaker machine | too heavy for most targets; protection |
| Android, iOS | the older 32-bit library in a loader | graphics interface version, 64-bit only |
| Game Boy to Mega Drive | code translation or an emulator core inside a wrapper | the port must be more than an emulator with a file |
| GameMaker, LÖVE, RPG Maker, Ren'Py, Godot, Unity | the engine's open runtime or a rewrite of the scripts | compiled native parts |

What each step asks to be tried first stands in `factory/experiments.json`.
