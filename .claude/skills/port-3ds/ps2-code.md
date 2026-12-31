# Missing code from the PS2 program

When the PC program is cut down (a demo) and the PS2 disc holds the full game, the missing classes can be translated from MIPS to C and connected to the PC program. You do not need the whole PS2 for this: only the logic is translated, while drawing, sound, physics and memory stay from the PC. Done for the bosses of XXL 2: 5 classes, 295 functions, the rest comes from the PC program.

## Order

1. **List of classes.** Compare the RTTI of the two programs. For each missing class write down its category, number, size, constructor and function table.
2. **The boundary.** Walk all calls starting from the function tables of these classes. If a function has a counterpart on the PC, do not translate it, call the PC one. Translate the others and walk on until the list stops growing.
3. **PS2–PC function pairs.** Look for them by the function tables of shared classes (the same slot), by shared callers, by constants and strings. Check a pair found only by similarity with your own eyes: some of those pairs turned out to be false.
4. **Translation.** One MIPS function is one C function, PS2 registers are a shared structure, the PS2 stack is its own block of game memory.
5. **Adapters** in both directions (section below).
6. **Data.** Copy the needed pieces of PS2 data into game memory and replace the addresses during translation.
7. **Class registration** with the same call the game uses for its own, right after the neighbouring class.
8. **Check** every place that has an object of the new class: loading, first frame, battle, victory, defeat, moving on.

A finished example is `ports/asterix-xxl2/boss/`: `gen/make.py` builds everything from scratch in 16 seconds, `boss_rt.h` and `boss_run.h` are the runtime and the adapters. The finished C file is derived from the game and does not go into the public copy.

## How the two programs differ (gcc for PS2 and MSVC for PC)

| What | PS2 | PC | How to fix it |
|---|---|---|---|
| Slot in the function table | the first function is at offset 8 | from offset 0 | subtract 8 when reading an address from the table |
| Destructor | the first argument is flags | flag 1 – free, 2 – array | your own function in slot 0 |
| Array of objects | 16 bytes before the array | 4 bytes with the count | create it by PC rules |
| Pointer to a member function | 12 bytes: shift, −1, function | 4 bytes | convert every structure that holds one: state tables, property descriptions |
| `this` and arguments | registers `a0`, `a1`… | `ecx` and the stack | adapter |
| Floating-point arguments | separate, `f12`, `f13`… | mixed with integers on the stack | write down the order for each function by hand |
| Boolean result | the whole register | only `al` | keep the low byte |
| Floating-point result | `f0` | top of the x87 stack | pop it, otherwise the stack overflows |
| Division by zero | the largest number | infinity | reproduce the PS2 behaviour |

## Symptoms and fixes

| Symptom | Cause | What to do |
|---|---|---|
| The level loads and immediately "call to address 0" | the property description is longer on the PS2, the function address is in another field | give the PS2 code its own structure during the call, move the answer into the PC fields |
| A needed data read returns garbage | the address is assembled from two instructions, and the parser looked only for 32-bit reads | also look for `ld`, `lq`, `lwl`/`lwr`: any read whose base is a `lui` |
| Wrong or frozen animations | the function has a floating-point argument but is not in the order list | compare automatically: every PC function whose calls are preceded by writes to `f12`–`f19` must be in the order list |
| A function is not found although the address is right | it is reached only through a jump or state table | add the functions that the copied data points to and walk their calls |
| An extra "constant" in another function | after a call the register already holds the answer, not the old `lui` | a call clears `v0`, `v1`, `a0`–`a3`, `t0`–`t9` |
| "Call to an unknown address" after the hero dies or leaves the level | addresses of cleanup functions are passed **as arguments** (arrays of nested objects), there are no direct calls | collect every code address loaded into a register and check that each is in the set (`gen/fptr.py` prints the missing ones) |
| No counterpart for an interface function | on the PC it was inlined into another one or the fields moved | do not put a stub: find the neighbouring functions of the same panel, compare the fields and call the existing PC function |
| The boss is dead but the next level does not open | the test broke the script: the boss was "killed" away from the trap, so the level's condition was not met | read the level script (below) and repeat its steps instead of looking for a translation error |
| The translation stopped at an MMI instruction | it is `memset`/`memcpy` from the PS2 library | write it as one line instead of translating it |
| An object spins in place without turning | global axis vectors (`0x5585a0`) are zeroed in the ELF because a static constructor populated them at startup | pre-populate `(1,0,0), (0,1,0), (0,0,1), (1,1,1), (0,0,0), (-1,0,0)` when packing PS2 data (`genboss.py`) |
| Traps/hits never register or "call to address 0" on first contact | activate/deactivate collider pairing was inverted (`clos2.py`) or `CCollisionNode` fields `+0`/`+4` are swapped (GCC: `next, vtable`; MSVC: `vtable, next`) | verify paired function bodies directly and patch `CCollisionNode` field offsets during translation |
| "Call to unknown address" when switching hero or when a projectile hits a crate | a 12-byte GCC member-function pointer struct was passed instead of a 4-byte PC pointer, or a virtual `vcall` with float args `f12`/`f13` shifted stack arguments and zeroed `owner` | unpack `R32(a2+8)` for member-function pointers and pass floats in the exact PC stack order for every `vcall` preceded by `f12`–`f19` writes |

## The level script is in the data, not in the code

In games on the Kal engine, what must happen after a battle, a door or a lever is written in the level file: conditions, event lists and **the names of all objects** (in French). Read it before guessing:

```bash
tools/_venv/Scripts/python ports/asterix-xxl2/check/scenario.py 9 "mort|druide"      # who sends what to whom
tools/_venv/Scripts/python ports/asterix-xxl2/check/scenario.py 9 --places           # where the sensors are
```

1. Find the event that is missing ("boss defeated", "go to point") and climb from it to its condition.
2. For each condition find out who fulfils it: a place, health, the end of a film, a counter.
3. Repeat the whole chain in the emulator and wait for the next level.
4. The names also check the translation: property 104 of the boss is labelled "Orientation X Positif", so our function 104 must return exactly that.

If the data has no names, look for a "number → string" reference table at the end of the file: editors often forget to remove it.

## Rules

- Name replacements and stubs in the game's README, in the part about what does not work.
- The probe writes the state of a new object at every change: without it "stands still" and "broken" look the same.
- **Check what the robot cannot play with "help".** In the probe, repeat exactly the code the game runs on a successful hit (health, panel, state change), and separately force the object through all its states. In the report write "with help", not "passed".
- Turn one-off commands that the build depends on into a script at once. The check: build from scratch and compare the files byte by byte.
- "Did not crash" is not "works". Count a battle only if the boss walks, hits, loses health, and the game goes on after the victory.
