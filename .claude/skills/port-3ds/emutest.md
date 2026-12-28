# Building and testing

```bash
bash tools/build.sh platform-test
python tools/emutest.py platform-test mods.txt
```

- The program reads `autotest.txt` from the SD card, presses the buttons itself, writes a log and screenshots. Format: `common/platform-test/tests/README.md`.
- Close every change with a line `#! field sign number`. Look at the screenshots yourself: the automatic check does not see hidden text or a hero behind a wall.
- The emulator is a separate copy in `build/azahar`. Do not touch the user's settings and saves.

## PC game (common/win32)

- Normal build: the checks `mods`, `targets`, `tiles`, `stereo`, `sound`, `input`. Run: `emu.py FOLDER SECONDS 0 CHECK`. All six are needed after every change that gets into the shared build.
- The robot walks the levels: `CC_EXTRA=-DWALK`, run with `play` or `play CAMPAIGN`. The level is set by `goto.txt`, the section by `sect.txt`.
- Measuring is `-DPROF`, comparing rewritten functions is `-DSKINTEST`. Details are in `common/win32/README.md`.
- Start the emulator only through the script: no window, no sound. At most three copies at a time, each with its own folder. Close only your own, by the full path to the file.
- Test mods as thoroughly as the game: they go beyond the limits the engine was designed for and find errors the game itself does not show.

## Pitfalls

The full table "symptom – cause – fix": [problems.md](problems.md).

- The standard devkitPro Makefile breaks when run from Git Bash: environment variables get lost between shells. That is why `tools/port.mk` has one level and full paths.
- `DEVKITPRO` in the system points to `/opt/devkitpro`, which does not exist.
- Without `TMP`, gcc writes temporary files to `C:\WINDOWS` and fails.
- Python on this machine prints in cp1252: switch the output to UTF-8.
- Azahar's replacement font lacks one Russian letter (U+0451). The console has its own font.
- Frame time in Azahar says nothing about console speed. Only a before-and-after comparison on one scene is useful.
- Azahar counts one CPU instruction as one cycle and ignores the cache, memory and GPU work. "30 frames in the emulator" is not a promise for the console; tell the human exactly that.
- **Before a run make sure the build is new:** the `.elf` is newer than the change and the build log has no errors. Otherwise you are testing the old program.
- Two emulators side by side need two folders of their own (in Burnout 3 the key `EMU=2`). Their saves differ: a run without a profile loops in the menu and does not count as a check.
- **After every run search for `unmapped` in the emulator's `user/log/azahar_log.txt`.** The emulator lets a read or write at an empty address pass, the console crashes on it. Normally there are zero such lines; turn the `PC` address into a source line with `arm-none-eabi-addr2line`. `common/win32/emu.py` looks for them itself and reports an error.
- **Short runs do not see leaks.** Before a build is handed over, the whole game must be played in one run: the robot leads the hero through the levels, the log records the memory in use. Example: `common/win32/test_walk.c`. In XXL this found a thread leak (a freeze after ~400 loads) and a read through a null pointer.
- **The robot helping itself is not yet a port error.** Look at the screenshots of that spot first. In XXL the robot "stood still" on a slide although the hero was moving: the hero's position in memory freezes during it.
- **One clean run is not enough.** The freeze in the crowd of Cesar's Challenge appeared only in the third minute of battle. Hold a heavy scene for at least 5 minutes.
- **On a freeze** the log has watchdog lines: registers and return addresses. If a register points to itself, look for a list closed into a loop.
- **Turn the null-pointer guard off in the robot's build,** otherwise it hides the error from the emulator.
- Azahar forgives errors on which the real GPU hangs. Compare drawing code with the hardware documentation ([recon.md](recon.md)) and check it on the console.

## A check must not read someone else's result

- Before installing a CIA into the test emulator, delete the previous installation of the same game. Otherwise `.app` files pile up in the folder and the old program starts (happened on 27.12.2026).
- Decide "installed" by the folder of exactly this game (`title/00040000/ID`). If you count every `.app` in the emulator, a neighbouring game passes for the new one and the installation is cut short (happened on 28.12.2026).
- Delete the previous `run.txt` before a run. If a run was stopped by timeout, the old log looks like a new one.
- A log without the line `done` does not count as passed. Repeat it alone with `WAIT=60` and find out whether it is a freeze or a lack of time.
