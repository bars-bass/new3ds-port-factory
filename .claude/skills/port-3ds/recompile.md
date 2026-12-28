# A Windows game on the New 3DS

**Read [problems.md](problems.md) first**: what broke in the previous port, symptoms, causes and the list of things to do before the first run on the console. Add new problems there too.

Base: `tools/_src/3ds-d2` (it has `aot.md`, `architecture.md`, `memory-budget.md` in its `docs` folder). Run `python tools/fetch.py x86` first.

- **AOT, not JIT.** Translating on the fly takes about 31 MB of 124 MB in 3ds-d2, translating at build time takes about 19 MB of code.
- **Do not commit the translator's output.** It is derived from the game file. Only the tool and the changes go into the repository.
- **Guest memory** is one block, host address = game address + base. Game addresses are never equal to console addresses.
- **Graphics.** Intercept engine calls (RenderWare), not Direct3D: the PICA200 has no pixel shaders.
- **Compare with the GPU documentation** (the list is in [recon.md](recon.md), "Comparing with the hardware documentation"). Because of these rules XXL stopped on the console although it worked in the emulator:
  - write every declared shader output completely (`xyzw`) and exactly once;
  - the described vertex attributes together must equal its stride, cover extra bytes with padding (types C–F);
  - do not put NaNs into commands, do not place two `mova` in a row.
- **A crash on the console (the crash screen shows a type and a code address):** translate the address with `arm-none-eabi-addr2line -f -i -e xxl.elf ADDRESS`. Keep `xxl.elf` next to every build you hand over: addresses from another build will not match.
- **Threads:** give the game's worker threads (music, loading) a higher priority than the main one and do not rely on `svcSleepThread(0)`: it does not let lower threads run, although Azahar does. The symptom is stuttering sound and a frozen film with a live frame. In tests the main thread must not yield at all (`plat_sleep` in `plat_3ds.c`).
- **Game threads:** on exit return the stack, TEB and ID, even if the game closed the handle before the thread ended. Test with dozens of threads in a row.
- **The game's address 0** is the base of the block minus the base of the file (usually 4 MB). Keep a page of zeros there, otherwise one read through a null pointer brings the console down (`plat_guest` in `plat_3ds.c`).
- **Buttons:** as on Nintendo: in menus A confirms and B goes back; in a level B is jump, A is attack, Y and X are actions. If the game uses one button for both, find the "menu is open" flag and keep two layouts (`pad_play`).
- **citro3d:** bind another shader before `shaderProgramFree`. `C3D_TexBind(1, 0)` and `C3D_TexBind(2, 0)` read address zero, do not pass an empty texture there.
- **Changes on the console without reinstalling:** `cia.py --luma`, folder `/luma/titles/TITLE_ID/`. The console installed an XXL update as a separate CIA but did not start it.
- **Make the console log before the first run:** a freeze watchdog, a GPU check one action at a time, the reason on the bottom screen (`gfx_pica.c`, `plat_3ds.c`).
- **Order:** translate the code → reach the menu without a picture → picture → first level → speed.
- **Compare function replacements** with the original on the same input, one at a time.
- **Translator:** `tools/x86aot` (see its README). Works without relocations. Order: `build.py` → `cc.py` → `diff.py`.
- **Run `diff.py` after any change to `emit.py` or `aot.h`.** Saving registers produced 510 mismatches at once; you cannot see them by eye.
- **Treat a mismatch as a translation error first,** and only decide from a trace that the test bench is to blame.
- **Code size:** the `packed` type makes gcc assemble a word from bytes; without it, and with exact register saving, the XXL code shrank from 18.7 to 7.8 MB.
- **Jump tables** may lack a zero element or use a negative index (`memcpy`, `memmove` from MSVC).
- The code in `3ds-d2/tools/aot` is tied to Diablo II 1.14d: addresses, the function list and imports must be moved into settings for a new game.

- **Run on the PC first** (`common/win32`): the build takes less than a minute and a crash shows the game address at once.
- **Check the disc protection before starting:** search the game file for `DeviceIoControl`, `hwpsgt`, `IDR_RCP`. Do not bypass the protection; you need a copy without it.

Status: the XXL code is translated and on the PC reaches the loading of the menu, where the TAGES protection stops it. With a copy without protection, levels and mods run in the New 3DS emulator. On the console (26.12.2026) the game starts, level 1 runs, battles work. GPU freezes were removed by complete shader outputs and an exact vertex stride. Speed on the console has not been measured.

## Speed

- Measure first (`-DPROF`), then change. Measure the same scene before and after. Remove a change without a gain.
- The "total" measurement lines come from the stack and may be stale. Use a counter to check that the function is really called.
- Compare a rewritten game function with the previous one while running, not only by eye. The old function may spoil its arguments on the stack: restore them before the second attempt.
- Replacing a function: the `NAT` list in `n3ds.py`, the code in `fast.c`. The usual `--wrap` has no effect if the call and the function are in one object file.
- Take the order of arguments from the calling code, not from a similar neighbouring function.
- The largest gain comes not from fast code but from skipping what is not needed: invisible and distant figures.
- When updating distant objects rarely, accumulate the skipped time and do not skip the first frame of a new object.

## Game limits and mods

- The engine has many lists with a fixed number of slots, and overflow is often not checked. A mod with hundreds of enemies overflows them. In XXL this uncovered a collision list for 50 bodies and a particle pool: the first corrupted memory, the second closed a list into a ring and the game hung.
- Do not add anything beyond the limit, but zero the object fields that the function was supposed to fill. Otherwise the garbage will strike elsewhere.
- First check whether the failure exists without your changes. An error of the game itself and an error of the port are fixed differently.
- A mod does not fit in memory: `mem=` in `mod.txt` and lighter levels (`tools/mods_slim.py`). Do not touch the full copy of the mod.

## Sound, frame and exit

- Look for clicks by recording what went to the speakers and comparing it with the source file. Jumps exactly at chunk borders mean the game writes into the part of the buffer being played.
- `C3D_FRAME_SYNCDRAW` waits for the next screen refresh even if the frame is late. For a heavy game that wastes up to 8 ms per frame.
- Exit without `exit()`: after `aptExit` call `__system_retAddr`, then `svcExitProcess`. Otherwise "Close" in the HOME menu hangs.
- Turn off debugging modes enabled to find a freeze right after you find it.

## Someone else's x86-to-C translation: lost registers

This happened in Burnout 3. Symptoms: a corrupted model, floating-point numbers in place of pointers, a freeze in a new place every time.

- A function is declared with an extra first register (`eax, ecx, …`) but is called through a method table as `(this, …)`. The object lands in `eax`, `ecx` holds garbage, and the write goes into someone else's memory.
- An integer result in `eax` was taken for a floating-point one in `xmm0`, or the other way round. The element number stays at the old register value.
- A floating-point argument in `xmm0` is missing from the function declaration.
- A write trap catches only one place, and the corruption wanders. It is faster to build a version that logs every new indirect call (who, whom, with which signature) and compare it with the declarations by script. Example: `ports/burnout3/calls.py`.
- Compare direct calls without running: the signature in the cast against the declaration, separately the number of arguments, separately "integer or floating-point".
- After a fix go past the place where it used to crash: a freeze after the event is invisible if you test only the race.
