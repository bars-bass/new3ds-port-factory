# x86aot — translating a 32-bit Windows binary into C for ARM11

Input: the user's game binary. Output: C files in `build/`. **The output is derived from the game binary: never commit or publish it.**

```bash
P="tools/_venv/Scripts/python -X utf8"; EXE=gamedata/asterix-xxl/disc/GameModule.elb
$P tools/x86aot/build.py $EXE build/xxl 64 60abce   # function discovery and translation, ~20 s
python -X utf8 tools/x86aot/cc.py build/xxl 12       # compile for ARM11, ~1–1.5 min
$P tools/x86aot/diff.py $EXE build/xxl 25 12         # differential test against original
$P tools/x86aot/show.py $EXE 60abce 40               # disassembler
```

| File | Role |
|---|---|
| `image.py` | loads the PE image as game memory, lists imports |
| `discover.py` | function discovery without relocations: calls, data pointers, constants, gaps |
| `emit.py` | translates one x86 function into one C function |
| `aot.h` | memory access, x87 FPU, division, string instructions |
| `diff.py`, `rt_test.c` | differential testing: runs x86 and ARM in Unicorn on identical random inputs, then compares registers, FPU stack, and memory |

## Design choices

- Game memory is a single contiguous block: host address = `c->mem` + guest address.
- Registers are local C variables. Only modified registers needed by the callee are written back to `Ctx` before a call.
- CPU flags are computed only where they are read.
- The x87 stack is a `double` array. `AOT_REAL=float` gives the 24-bit precision mode that Direct3D 9 enables on PC (not tested yet).
- `cpuid` must report no MMX, SSE, or 3DNow: those instructions (9,636 occurrences) are not translated and trap into `aot_trap`.
- XXL entry point is `0x60ABCE`: before it sits a stub that loads `revolt.dll`.

## Reading differential test results

- "Could not verify" — the original binary itself crashed on random inputs. This is neither a translation bug nor a pass.
- "Matched" — results matched on the tested inputs. Unvisited branches are not verified by this.
- Calls outside the code section (Windows APIs, random pointers) hit an identical stub on both sides. If it pops the wrong number of arguments, the run is discarded.
- Any mismatch is re-checked in fresh emulators step-by-step with 2, 0, and 4 entries on the x87 stack. Runs producing `NaN` from random data are discarded: `NaN` sign bits differ between ARM and x86.
- `SEED=N` changes the random inputs; `SHOW=N` sets how many mismatches to print.

## Results for XXL (24.12.2026)

| Metric | Value |
|---|---|
| Functions found | 10,844 (expanded to 11,058 after running the game) |
| Compiled for ARM11 | all 64 units with zero errors, 7.8 MB of code |
| Matched original | 7,004 (53% of code bytes) |
| Diverged | 4: `5a6b70`, `5a6bd0`, `5a6c30`, `5a6c90` — CPU detection, expected |
| Could not verify | 3,836 |

After expanding discovery, with a different random seed and fewer runs: 11,058 functions, 6,515 matched, 6 diverged. Four of those are CPU detection, `45f850` is unaligned addresses, and `61e84c` jumps into a fragment discovery did not mark as a function (not investigated yet).

Differential testing caught bugs that would have broken gameplay: lost registers across tail calls and after `switch`, and missed jump tables inside `memcpy` and `memmove`.

## Watch out on real hardware

- gcc assumes word pointers are 4-byte aligned. If the game reads and writes unaligned **overlapping** words, results may differ (`45f850` on random inputs).
- Guest memory accesses are unaligned. ARM11 permits unaligned `LDR`/`STR`, but not `LDM`/`STM` or `VLDR`/`VSTR` across word boundaries. Unicorn does not catch this: verification on a real New 3DS is required.
