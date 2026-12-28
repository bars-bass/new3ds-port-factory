# XXL 2 bosses lifted from the PS2 executable

The PC demo binary omits five classes: boss, arena grid, cell, attack sequence, and ground decal. They are translated from PS2 MIPS to C and linked into the PC binary; rendering, audio, physics, and memory remain on the PC side.

```bash
tools/_venv/Scripts/python ports/asterix-xxl2/boss/gen/make.py      # generates boss.c and boss_table.txt from scratch (~16 s)
```

| File | Role |
|---|---|
| `boss.c`, `boss_table.txt` | generated output: 299 functions and 63 PC entry points. Derived from the game binary, never published |
| `boss_rt.h` | PS2 registers/memory bridge, PC calls, boss UI bar animations |
| `boss_run.h` | spawning objects, class registration into the game, test harness and helper hooks |
| `gen/` | PS2 ELF analysis, function pairing, `mips2c.py` lifter; `fptr.py` finds missing functions, `fsig.py` resolves float argument order |

Without `boss.c`, the port still builds as before and skips straight past boss arenas.

## Boss mechanics

The boss moves across arena tiles and charges the hero. You must stun it (state 15) and hit its weak spot with a projectile to remove 1 HP (state 17). It has 3 HP; the third hit enters state 19.

| Boss field | Meaning |
|---|---|
| `+1824` | state (0–20) |
| `+1812` | remaining HP |
| `+1820` | state table (12 bytes per entry) |

## Testing

Flags: `-DKAL_TOUR -DPAD_SEQ`. `tour.txt`: `5 11:0 99:0` warps to level 11 after 5 s and stays. `boss.txt`: `SECOND:STEP` actions from fight start (test helper, not a manual clear).

| Step | Action |
|---|---|
| 0–20 | force boss state |
| 99 | apply damage using the game's own hit code |
| `97:x:y:z`, 95 | pin boss at position / release |
| `96:x:y:z`, 94 | pin hero at position / release |

**The final blow must land on the trap.** Otherwise the level condition ("boss dead and standing on trap") never triggers and the exit door stays shut. Inspect conditions and coordinates with `../check/scenario.py`:

```bash
tools/_venv/Scripts/python ports/asterix-xxl2/check/scenario.py 9 "mort|druide"
tools/_venv/Scripts/python ports/asterix-xxl2/check/scenario.py 9 --places
```

## Verified

28.12.2026, emulator, **boss hits and positioning triggered by the test helper**:

| Level | Post-victory progression |
|---|---|
| 8 | cutscene, loads level 2, sector 6 |
| 9 | cutscenes, loads level 4, sector 3 |
| 10 | cutscene and "Double Tornado" combo unlocked, loads level 6, heroes movable |
| 11 | ending cutscenes, save screen, return-to-Las-Vegum prompt |

Hero death restarts the sector cleanly across repeated retries. **Untested:** beating bosses with manual combat without test assistance, and real hardware.

After victory: defeat cutscene plays, door opens, hero reaches the druid, rescue cutscene plays, and level 2, 4, or 6 loads. Level 11 plays the ending cutscene, opens the save screen, and asks whether to return to the Las Vegum entrance.
