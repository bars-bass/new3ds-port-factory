# The robot plays the whole game

A mandatory autonomous step. No human is needed: the robot plays, the program gives the verdict itself, and whoever leads the port fixes the errors. No build counts as finished until this step is passed.

## Commands (asterix-xxl)

```bash
python tools/robot.py              # 60 s per level, about 3 minutes: after every change
python tools/robot.py --full       # every level to the end: before a release
python tools/robot.py --marathon   # the whole game in one run, up to 90 minutes: leaks
python tools/robot.py --mod caesar-bet --full        # the same for each mod and add-on
python tools/robot.py --check build/xxl2/full-auto.txt   # verdict on a finished log of any game
```

Take Python from `tools/_venv/Scripts/`. Start long runs in the background. The report is `build/robot/report.md`, logs and screenshots are in `build/robot/L*/`.

| Verdict | Means | What to do |
|---|---|---|
| DONE | the game itself counted the level | look at the screenshots and the number of "helps" |
| TIME | time ran out, no failures | normal for a quick run; in a full one find out where the robot got stuck |
| STALL | frames or the robot stopped | watchdog lines in the log, the address through `addr2line` |
| FAIL | crash, stop, empty address, no log | fix before anything else |
| LEAK (the tool prints this word in Russian) | more memory is in use on the second entry | find what is not freed |

## Order of the step

1. Build the robot. Turn the null-pointer guard off in this build: the emulator must see such reads.
2. A quick run of all levels. Fix FAIL and STALL at once and repeat only that level (`--levels 4`).
3. A full run of all levels, then the marathon in one run. A short run does not see a leak: in XXL the freeze came after about 400 loads.
4. The whole game in a loop twice: memory on the second entry must not grow.
5. Hold a heavy scene for at least 5 minutes.
6. The same with 3D (`D3=50`), in every language, for every mod.
7. Look at the screenshots yourself. The log cannot tell a black screen from a picture.
8. Write into the game's README: the date, what was passed, how many times the robot helped itself, what was not checked.
9. After fixing an error repeat the whole quick run, not one level.

## A robot for a new game

Build it in steps, each one is already useful:

1. **Timed buttons.** Menu, language, new game, first battle. No game addresses are needed. Ready: the `AUTO_*` keys in `plat_3ds.c` and `ports/asterix-xxl2/cia_test.sh`.
2. **All levels in a row.** Entering a level by number past the menu (in XXL, `goto.txt`). Catches loading failures, memory and textures of every level.
3. **All transitions.** Every door and section border, there and back.
4. **Playing through.** The robot reads goals from game memory and leads the heroes to them. Example: `common/win32/test_walk.c`: zones, squads, levers, gates, films.
5. **Battles with honest buttons,** without invincibility, against the main enemies.

Rules for the robot:

- The game itself counts a level, not the robot.
- When the robot intervened (moved the hero, triggered an event), write "help" into the log. This is not a port error, but not a passed place either: check it separately.
- Write progress to the log at least every 30 seconds. Otherwise you cannot tell a stop from a long scene.
- The same run must be repeatable: the same buttons, the same start. Otherwise speed before and after cannot be compared.
- Carry fixes over between games on one engine. After a find in one game check at once whether the same place exists in the others, and run the comparison "old function against new" there on thousands of calls.
- **The hero must die at least once on every kind of level.** A run in which the robot only survives will not see that the game closes after a death (this happened in the full XXL 2).
- **"Help" must repeat the game's conditions,** not only the result. A boss killed away from the trap leaves the door closed, and that looks like a port error. Read the level script first: `ports/asterix-xxl2/check/scenario.py`.
- **Reach the end of the game:** the last film, the save screen, what comes after it. In a demo program that is exactly where the exit was.
- Battle commands in `seq.txt` (`-DPAD_SEQ`): `F` – forward, `f` – forward and attack, `G` – back and attack, `H` – attack on the spot.
- Test levels in several emulators at once, at most three.
- Put the emulator settings and starting files back as they were, even if the run was cut short.
- Test the verdict itself: feed it a log with a crash and make sure it is called FAIL.
- **An emulator without a frame limit** (`frame_limit=0`, `frame_limit\default=false` in `qt-config.ini`) runs the same test twice as fast. Do not measure port speed this way.
- **In menus the robot presses only A.** Random arrows and B lead to "Quit game → Yes", and the run ends without an error.
- **All levels in one run, not separately.** In Olympic Games every state passed on its own, while in a row the port stopped on the 6th (textures were not released) and on the 13th (system handles ran out).
- **Count not only memory, but also handles:** `k_objects()` in `common/win32/kernel.c` logs how many events, locks, threads, and files are open and where they were created. To see what took memory, use `-DMEM_LEAK` and `mem_leak()` after every load. Windows tolerates leaks when a game does not close handles; the port has 511 slots.
- **Take goals from the game's own conditions.** For the Kal engine: `ports/asterix-xxl2/check/goals.py` dumps each level's condition tree; `walk2.c` asks the game what is missing and does it (enter a trigger, fight a squad, hit a lever, stand on a plate).
- **Move the hero into all position fields** and wait until a film or ride releases them. A stationary hero does not trigger sensors: keep stepping in place.
- **Hit the enemy that belongs to the target squad.** Otherwise the robot swings for minutes next to the wrong enemy.
- Checking a condition from the robot can clear a game event. If you read it, restore its previous flag.

## What the robot does not prove

- Speed and freezes of the real GPU: the emulator does not show them.
- Jumps, ropes and puzzles, if the robot flies through walls.
- The difficulty of battles and how comfortable the buttons are.
- Sound: write it to a file and compare it separately (the `sound` check).

The last 5 minutes on a real console are played by a person when there is one; until then the port is "emulator only".

## State

| Game | Step | Checked |
|---|---|---|
| asterix-xxl | 4 | 26.12.2026 levels 1–6 and the finale in one run, 73 minutes; 27.12.2026 each level separately (`--full`): all six to the end; level 4 needs 27 minutes, so it gets `--sec 2700`, 3 helps |
| asterix-xxl2 (demo) | 1 | 27.12.2026: menu, Las Vegum, battle, 55 s |
| asterix-xxl2 (full) | 1 | 28.12.2026: "New game", level 1, the demo's time limits removed and passed; battles on levels 8–11 with "help", after them levels 2, 4, 6 and the finale open; not played through as a whole |
| asterix-olympic (demo) | 1 | 27.12.2026: menu, temple, conversations, 62 s |
| asterix-olympic (full) | 1 | 28.12.2026: "New game", level 1, buttons in the level and in pause, time limits removed and passed; not played through as a whole |
