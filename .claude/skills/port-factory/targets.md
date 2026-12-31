# Stage 3: the target pack

A target pack is everything the factory must know about one machine. Without a complete one no line of a port is written.

```bash
python tools/target.py list
python tools/target.py validate new3ds      # what is missing
python tools/target.py smoke new3ds         # test program built and run in the emulator
```

## What is in it

`factory/targets/<id>.json`, plus a skill `.claude/skills/port-<id>/` with its chapters.

| Field | Contents |
|---|---|
| `limits` | memory for a program (not of the whole machine), frame time, package size, and what else ends ports there. Each with `basis` (documented, measured, chosen, estimate) and a source |
| `toolchain` | name, address, how to get it, a command that proves it is installed |
| `emulator` | the same; how to run it without window and sound; what it proves and **what it does not** |
| `smoke` | commands that build a small program and photograph it in the emulator |
| `audit` | static check of a port's code before it is built |
| `package` | the formats a player installs, and how they are made |
| `families` | the kinds of bugs of this machine, with their chapter |
| `problems` | symptom, cause, fix: grows with every job |
| `decisions` | what replaces questions about screens, buttons and special hardware |
| `gates` | extra evidence this machine asks for |
| `status` | `draft` (cannot be used), `usable` (complete), `proven` (its test program ran) |

`new3ds` is the first pack and the example for all others; its skill is [port-3ds](../port-3ds/SKILL.md).

## Making a pack for a machine that has none

Do it in this order; each step can end the job early.

1. **The machine.** `python tools/machines.py NAME`. No row: add one to `factory/machines.json` with its source.
2. **The draft.** `python tools/target.py new NAME`. It fills in the numbers of the table and lists toolchains and emulators from Port Radar, best first.
3. **The toolchain.** Take the one most finished ports of that machine use. Check its licence and last change, read its own documentation. Copy its address and its check command from there, not from a card.
4. **The emulator.** It must start a program from the command line and leave a picture and a log. Run it without window if it can. None exists: the pack cannot be proven, the job is `blocked` unless `write_to_console` is allowed and a console is at hand.
5. **The limits.** Memory a program really gets, largest texture, largest file, stack of a thread. From documentation, or measured with a small program. The table's memory is that of the whole machine: replace it.
6. **The test program.** Smallest thing that shows a moving picture, plays a tone, reads a button and writes a log. Put it into `common/platform-test-<id>/`. It is the first thing that ever runs there; everything later is compared with it.
7. **The families.** Write `families.md` for the machine. Go through the eight general ones below and say what each looks like there.
8. **The audit.** Rules in `factory/targets/<id>.rules.json`. Each rule is a pattern with `family`, `why`, `fix`, a `bad` example it must find and a `good` one it must leave alone; `validate` tries both. Start with what the documentation of the toolchain forbids.
9. **The decisions.** Screens, buttons (yes and back as on that machine), sleep, special hardware.
10. **The skill.** `SKILL.md` with name and description, stages with their gates, chapters. `problems.md` may begin with a heading and one sentence.
11. `status: usable`, then `python tools/target.py prove NAME`: validate, toolchain, emulator, test program. All pass: `proven`.

Do not write down what you did not look up. An honest `estimate` is better than a number without a source.

## The eight general families

The New 3DS chapter ([families.md](../port-3ds/families.md)) is about one machine, but each family has a relative everywhere:

| Id | General form | Ask on a new machine |
|---|---|---|
| F1 | a parameter left out because it seemed optional | which calls have undefined defaults? |
| F2 | arithmetic of the graphics chip or of the processor differs | NaN, division by zero, precision, denormals? |
| F3 | cores, caches and transfers see different memory; unaligned access | who must flush what, and when? |
| F4 | textures: size, order of bytes, mipmaps, reading while drawing | which sizes and layouts are allowed? |
| F5 | something small costs a whole frame | what does the chip do slowly: blending, depth, state changes? |
| F6 | shortcuts in the scene: missing walls, frozen people | is everything of the original there and moving? |
| F7 | files: size, name, case, speed of small reads | limits of card, disc and archive? |
| F8 | what is only wrong in the finished package | test keys, old overrides, versions, missing rights? |

A new kind of bug that fits none gets a new number in the chapter and in `families.ids`.

## Learning

When a cause was found: write it into `problems.md` or `families.md` of the pack (what one saw, why, what helped), add an audit rule or a check when a program could have seen it, then `python tools/factory.py cause JOB N --family F3 --file ... --text "phrase from the new entry"`. The release gate stays shut until every failed attempt has one.
