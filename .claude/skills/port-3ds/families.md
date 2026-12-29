# Universal 3DS Port Bug Families (Pre-Build Gate)

When a defect is found in one port, **do not write a one-off rule for one game or one symbol**. Classify it into its **bug family** below and enforce the family-wide invariant across **every** port (PC, PS2, Xbox, PSP, GameCube, OpenGL, D3D, custom engines, source ports, static recompilers) **BEFORE compiling and BEFORE running Azahar**.

Automated pre-build gate (must pass with `0 errors` **before** building or launching the emulator):
```bash
python tools/audit_3ds.py ports/<game> [common/<shared>]
# Before release / CIA packaging:
python tools/audit_3ds.py ports/<game> --romfs <romfs_dir> --bin <code.bin>
```
`tools/build.sh` runs `tools/audit_3ds.py` automatically before `make`.

---

## F1. Omitted "Optional" Hardware, Register, Struct, and Service Parameters
**Why it happens across all ports:** Azahar silently fills defaults and ignores hardware bits, struct fields, shader inputs, and `.rsf` service permissions that real New 3DS / PICA200 / Horizon OS strictly enforces.

**Universal rule for the whole family:**
- **Never omit a parameter, bit, struct field, register, or service because it looks "optional" or works in Azahar.**
- Prefer official `citro3d`/`libctru` initializers (`C3D_TexInitWithParams`, `C3D_DrawArrays`, `C3D_DrawElements`). Whenever building any GPU/driver struct or raw command list manually, verify bit-for-bit against `libcitro3d`/`libctru` disassembly and explicitly initialize **every** field and format-specific bit (e.g., `GPU_TEXTURE_ETC1_PARAM` for `GPU_ETC1`, `GPUREG_GEOSTAGE_CONFIG2` around raw `GPUREG_DRAWARRAYS`, trailing vertex stride padding `0xC..0xF`, `GPUREG_ATTRIBBUFFERS_LOC`, `GPUREG_FRAMEBUFFER_FLUSH`/`INVALIDATE`/`EARLYDEPTH_CLEAR`).
- Initialize **all 12** fixed vertex attributes via `C3D_FixedAttribSet` at startup and bind **every** input register declared by the active vertex shader.
- Re-sync **all** required state on shader/target/display-mode switches (`C3D_RenderTargetSetOutput`, `gfxSet3D`/`gfxSetWide` guarded against `CFG_MODEL_2DS`, viewport, shader bool/float uniforms).
- Never mix `gfxFlushBuffers()` with `citro3d`.
- Declare every used Horizon OS service explicitly in `.rsf` (`ir:rst`, `cfg:u`, `ndsp`, `soc:U`, `ac:u`, etc.).

---

## F2. Shader Arithmetic, Output Completeness & PICA200 ISA Hazards
**Why it happens across all ports:** Any engine can emit degenerate vertices (`0`, negative, `w == 0`, zero-length normals/vectors). Azahar silently drops `NaN`/`Inf` vertices, whereas real PICA200 hard-locks the GPU pipeline.

**Universal rule for the whole family:**
- Guard **every** `rcp`, `rsq`, and `lg2` in every `.v.pica`/`.g.pica` shader with a positive lower clamp (`max rN.x, eps.xxxx, rN.x`), and treat degenerate homogeneous/screen-space `w <= 0` as `1.0`.
- Respect PICA200 ISA operand rules: constants/uniforms belong in `src1` (never `src2` on `add`/`mul`/`max`/`min`/`dp3`/`dp4`/`dph`/`mad`); spell out all 4 swizzle components when writing `.zw` in `picasso`.
- Write **all 4 components (`xyzw`)** of every declared `.out` register unconditionally, exactly once.
- Run a startup `selftest()` on every vertex shader with edge-case inputs (`0`, negative, `w = 0`).

---

## F3. Memory Coherency, Cache Flushes, Cross-Core IPC & ARM11 Threading Hazards
**Why it happens across all ports:** Real New 3DS has an ARM11 D-cache, uncached VRAM, strict ARMv6K alignment traps, cooperative same-priority scheduling, and non-thread-safe global `libctru` IPC handles (`gspGpuHandle`). Azahar has no D-cache, forgives unaligned loads, and rarely triggers cross-core IPC races.

**Universal rule for the whole family:**
- Explicitly flush **every** CPU-written `linearAlloc()` buffer read by GPU or DSP (dynamic vertex/index rings, staging buffers, FCRAM textures, video frames, NDSP audio buffers) before submission.
- In any multi-threaded port, **never** call `GSPGPU_FlushDataCache`, `C3D_TexFlush`, or `DSP_FlushDataCache` (they share non-thread-safe `gspGpuHandle` IPC). Always use direct kernel `svcFlushProcessDataCache(CUR_PROCESS_HANDLE, ptr, size)`.
- Emit `__dsb()` after direct CPU writes to uncached VRAM before PICA200 reads it.
- Never free/overwrite GPU or DSP resources in flight (defer frees past next `C3D_FrameBegin`; check `ndspWaveBuf.status != QUEUED/PLAYING`).
- Never cast arbitrary byte pointers to `float*`/`double*`/`uint64_t*` (ARMv6K `VLDR`/`LDRD` Data Abort — always use `memcpy`).
- Never call `linearRealloc`/`vramRealloc` (`NULL` stubs), `svcExitThread` (leaks TLS/stack — use `return`/`threadExit`), `svcSleepThread(0)` (does not yield to lower priorities), or `osGetTime()` for deltas (use monotonic `svcGetSystemTick()`).
- Remember Horizon OS Core 1 allows **at most one** app thread (always provide Core 2/0 fallback when spawning worker threads on Core 1); join/free all workers before shutdown (`ndspExit → C3D_Fini → gfxExit → romfsExit → aptExit`).

---

## F4. Texture Sampling, Atlas Bleed, Mipmap & Target Aliasing Hazards
**Why it happens across all ports:** Adapting foreign texture formats, atlases, or render targets to PICA200 easily violates tiling/mipmap rules or introduces frame-order hazards.

**Universal rule for the whole family:**
- Never synthesize mipmaps (`automip`) over single-level textures or texture atlases (`levels == 1`), and never override the original engine's mipmap filter (`NONE`/`NEAREST`/`LINEAR`) — adjacent atlas tiles bleed and flicker on movement.
- Enforce PICA200 dimensions: PoT in `[8, 1024]`, mip chain floor `8×8` (`maxLevel <= C3D_TexCalcMaxLevel(w, h)`).
- Never pass `NULL` to `C3D_TexBind` (bind a shared 8×8 white VRAM texture instead), and verify no TexEnv stage (neither RGB nor Alpha) samples an unbound texture unit.
- Call `C3D_FrameSplit(0)` before sampling a freshly rendered FBO texture or issuing mid-frame clears/transfers; never bind the same texture as active target and active sampler simultaneously; deduplicate redundant `C3D_RenderTargetClear` calls before the first draw.

---

## F5. PICA200 Hardware Performance Cliffs (Invisible in Azahar)
**Why it happens across all ports:** Azahar executes at desktop speed and masks fillrate, VRAM RMW, texture-cache thrashing, and shader cost that drop real New 3DS from 30 FPS to 4–6 FPS.

**Universal rule for the whole family:**
- Use `C3D_ColorLogicOp(GPU_LOGICOP_COPY)` instead of `C3D_AlphaBlend` for all opaque and `SRC=ONE, DST=ZERO` draws (blend enables VRAM Read-Modify-Write and halves fillrate).
- Keep `C3D_AlphaTest(false)` on solid opaque geometry to preserve hardware early-Z; never enable `C3D_EarlyDepthTest(true)` by mistake (it compares against a single constant `ref`, not the Z-buffer).
- Place active textures in on-chip VRAM (`C3D_TexInitVRAM`, reserving >=1.2 MiB headroom and keeping color/depth in opposite 3 MiB banks), checking `NULL`/`false` with FCRAM fallback.
- Use a branchless fast vertex shader for the dominant unlit/single-tex geometry; avoid `C3D_FRAME_SYNCDRAW`; use dynamic `800×240` UI / `400×240` 3D (with hysteresis) when 3D exceeds 60K tris/frame.
- Never cull geometry by a crude single world-axis extent (`zr`); use camera-aware frustum / fog-end culling.

---

## F6. Scene Fidelity Shortcuts & Incomplete Asset Conversion
**Why it happens across all ports:** Skipping auxiliary scene layers, animated palettes, or world animations during bring-up leaves invisible walls, missing gameplay cues, frozen NPCs, or unreadable text.

**Universal rule for the whole family:**
- Render every collidable/gameplay-visible object slot (walls, barriers, cones, arrows, signs) and evaluate CLUT/palette animations whose base frame has `alpha = 0`.
- Keep world animations (people, crowds, flags, rotating props) live via compact quantization/deduplication/LZ4 rather than baking them static.
- Verify UI/HUD/prompt readability at 3DS resolution, Nintendo button icons/mapping, polished Home Menu banner (256×128) & icon (48×48), and self-contained RomFS CIA packaging.

---

## F7. Storage, RomFS, Save Durability & `soc:U` Networking Quirks
**Why it happens across all ports:** `devkitARM` / Horizon OS differs from desktop POSIX in 32-bit offsets, handle limits, case sensitivity, FAT32 buffering, save flushing, and socket error codes.

**Universal rule for the whole family:**
- Keep every file inside `romfs:/` or `sdmc:/` strictly `< 2 GiB` (`off_t` is 32-bit signed in devkitARM); total CIA `< 4 GiB` (FAT32).
- Normalize all `romfs:/` paths to one consistent case (`romfs:/` is strictly case-sensitive).
- Keep open file count well under `FOPEN_MAX` (20); never use `_IONBF` on SD reads (use 32–64 KiB `_IOFBF`); always call `fflush` + `fsync` before `fclose`/`rename` on SD saves and crash/watchdog logs (so logs survive hardware hangs!), and `ARCHIVE_ACTION_COMMIT_SAVE_DATA` on title SaveData.
- Handle both POSIX `errno` and raw negative `soc:U` `SO_ERROR` values (`-26` = `EINPROGRESS`, `-7`, `-6`, `-38`).

---

## F8. Build, Patch, Override & Test Environment Hygiene
**Why it happens across all ports:** Stale overrides, leftover debug flags, or polluted emulator folders silently test the wrong binary or hide real bugs.

**Universal rule for the whole family:**
- Delete stale `/luma/titles/<TID>/` overrides whenever reinstalling a full CIA (Luma always overrides installed CIAs).
- Byte-scan every release `code.bin` to confirm zero leaked debug/test markers (`tour.txt`, `seq.txt`, `DRAW_DIAG`, `WALK_TEST`) and the expected version string.
- Clear previous test installations and `run.txt` before every emulator run; require `0 unmapped` in `azahar_log.txt`, `done` in log, and both programmatic (`PIL.Image.getextrema() > 15`) and visual screenshot verification across ALL display modes (`800×240`, `400×240`, `3D`).
