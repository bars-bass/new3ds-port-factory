# New 3DS hardware and speed

Labels: **[ours]** – checked in this project; **[others]** – described in someone else's port and not checked by us (sources in [sources.md](sources.md)). Rules about shaders and vertices are in [recompile.md](recompile.md), failure symptoms in [problems.md](problems.md).

## Explicit parameter completeness rule (zero "optional" omissions)

- **[ours]** **Always pass and initialize ALL hardware, register, struct, and API parameters explicitly** — even when some fields appear optional, defaulted, or harmlessly ignored in Azahar. Real New 3DS / PICA200 hardware hangs or corrupts graphics on omitted flags/registers:
  - **Textures (`C3D_Tex`):** prefer `C3D_TexInitWithParams`; if populating `C3D_Tex` manually, explicitly set every field (`data`, `fmt`, `size`, `width`, `height`, `border`, `minLevel`, `maxLevel`, `lodBias`, `param`) and **always** OR in `GPU_TEXTURE_ETC1_PARAM` (`BIT(5)`) for `GPU_ETC1` (omitting it scrambles ETC1 into vertical stripes on real PICA200 while Azahar ignores bit 5).
  - **Vertices & attributes (`draw`):** initialize **all 12** fixed attributes via `C3D_FixedAttribSet` at startup; bind **every** input register declared by the active vertex shader (`tot = input count`); emit trailing padding (`0xC..0xF`) up to exact `stride` for every loader; when emitting raw PICA200 commands, explicitly emit `GPUREG_ATTRIBBUFFERS_LOC`, `GPUREG_VSH_ATTRIBUTES_PERMUTATION_LOW/HIGH`, `GPUREG_GEOSTAGE_CONFIG2 (0x0253, mask=1) = 1/0` around `GPUREG_DRAWARRAYS`, and `GPUREG_FRAMEBUFFER_FLUSH`/`INVALIDATE`/`EARLYDEPTH_CLEAR` before target switches and frame end.
  - **Shaders (`.v.pica`):** write all 4 components (`xyzw`) of every output exactly once; guard **every** `rcp`, `rsq`, and `lg2` against `0`/negative inputs using `max` with an `eps` constant (in `src1`, since PICA200 `src2` forbids constants!) and treat `XYZRHW` `pos.w <= 0` as `1.0`; re-sync **all** required bool/float uniforms (`isFlat`, etc.) on shader switches.
  - **Cache & cross-core IPC:** flush **every** CPU-written `linearAlloc` buffer via direct `svcFlushProcessDataCache(CUR_PROCESS_HANDLE, ...)` instead of `GSPGPU_FlushDataCache`/`DSP_FlushDataCache` from worker threads (`gspGpuHandle` is not thread-safe across cores); emit `__dsb()` after direct CPU writes to uncached VRAM.
  - **Display output, `.rsf`, and overrides:** explicitly re-call `C3D_RenderTargetSetOutput` + `gfxSet3D`/`gfxSetWide` (guarded against `CFG_MODEL_2DS`) on every `800×240`/`400×240`/`3D` switch; list every required service in `.rsf` (`ir:rst`, `cfg:u`, `ndsp`, `soc:U`, `ac:u`, etc.); delete stale `/luma/titles/<TID>/` overrides whenever reinstalling a full CIA.

## Memory

- **[ours]** A CIA gets 124 MB, a `.3dsx` gets 96 MB. Measure memory on an installed CIA.
- **[ours]** Give the normal heap the minimum and linear memory the rest. The GPU reads from linear.
- **[ours]** Do not free a model, texture or buffer that the GPU is still drawing. Put it in a list and free it after the next `C3D_FrameBegin`. The authors of Silent Hill 2, GTA SA and pocketport-anything write the same: this is the most common cause of freezes that happen only on the console.
- **[ours]** **Explicit CPU→GPU/DSP D-cache flush is mandatory for EVERY `linearAlloc()` buffer**: dynamic vertex/index rings (`ring[]`), `glBufferData`, staging buffers before `C3D_SyncDisplayTransfer`/`TextureCopy` (`GSPGPU_FlushDataCache(base, used_bytes)` before `C3D_FrameEnd(0)`), CPU-written FCRAM textures (`C3D_TexFlush(&tex)`), and NDSP audio buffers (`DSP_FlushDataCache` or `svcFlushProcessDataCache` when `APT_SetAppCpuTimeLimit` causes IPC jitter). Azahar has no D-cache, so a missing flush passes in the emulator and hangs real PICA200 hardware (caught on frame 4 of Burnout 3).
- **[others]** `linearRealloc()` and `vramRealloc()` in `libctru` are unimplemented stubs (`NULL`). Pre-allocate fixed arenas/rings and log the largest contiguous free block alongside total free space.
- **[others]** The 6 MiB VRAM is split into two independent 3 MiB banks (`Bank A` / `Bank B`). Keep color and depth buffers in opposite banks, and always check `NULL` from `C3D_RenderTargetCreate*` and `false` from `C3D_TexInitVRAM` (per-bank fragmentation).
- **[others]** Call `C3D_FrameSplit(0)` before sampling a texture just rendered via `C3D_RenderTargetCreateFromTex` or before any mid-frame clear/transfer on an already-drawn target. Never bind the same texture as active render target and active sampler simultaneously.
- **[others]** PICA200 texture dimensions must be powers of two in `[8, 1024]`, and mipmap chains must stop at `8×8` (`maxLevel <= C3D_TexCalcMaxLevel(w, h)`): sub-8px mips corrupt Morton/ETC1 tiling.
- **[others]** `C3D_AlphaTest(true)` disables hardware early-Z rejection: keep `AlphaTest(false)` on solid opaque geometry and draw alpha-tested cutouts/foliage afterwards. `C3D_EarlyDepthTest` compares against a single constant `ref`, not the Z-buffer — do not enable it by mistake.
- **[others]** A cache with a limit of zero silently recomputes everything every frame. Print the hit rate.
- **[ours]** Every limit needs a rule about what to skip. Crashing is not an option.

## Cores, threads and lifecycle (APT)

- **[others]** Core 2 on the New 3DS is not always available: P3P3DS writes that it needs the flag `0x2000` in the exheader or BASE-type memory. If refused, work on core 0. `APT_SetAppCpuTimeLimit` opens core 1, and **at most one** app thread is allowed on core 1 (a second `threadCreate(..., 1, ...)` returns `NULL`).
- **[others]** Same-priority threads on the same core are strictly **cooperative** in Horizon OS (no time-slicing): yield via blocking or `svcSleepThread(ns > 0)` (`0` never yields to lower priorities). Valid userland priorities are `[0x18..0x3F]` (lower = higher); derive offsets from `svcGetThreadPriority`.
- **[others]** Worker threads must exit via `return` or `threadExit()` — **never `svcExitThread()`** (leaks libctru stack/TLS). Allocate `>= 32–64 KiB` stacks for workers calling `stdio`/FS/LZ4.
- **[others]** On ARMv6K (ARM11), multi-word and VFP instructions (`LDRD`, `STRD`, `LDM`, `VLDR`, `VLDM`) always trigger a hardware Data Abort on unaligned addresses (Azahar forgives them). Never cast arbitrary `uint8_t*` buffers to `float*`/`double*`/`uint64_t*`; use `memcpy`.
- **[others]** Sound, file reading or preparing GPU commands are moved to core 2. Moving does not always speed things up: in GTA SA decoding textures on a second core made it 0.8 ms worse.
- **[ours]** The music thread has a higher priority than the main one. Yield time with a real sleep.
- **[ours]** Return the stack and the ID of every finished thread; on exit join & free all workers first, then shut down in reverse order (`ndspExit → C3D_Fini → gfxExit → romfsExit → aptExit`) to prevent HOME "Closing Software…" hangs.
- **[others]** Call `aptMainLoop()` every frame (including loading screens and cutscenes). In `aptHook` on `ONSUSPEND`/`ONSLEEP`, pause I/O, audio, and GPU workers without tearing down `citro3d`, and never call `gfxFlushBuffers()` in a `citro3d` port.
- **[others]** Use `svcGetSystemTick()` (monotonic, pauses during sleep) for all deltas, physics, and timeouts — never `osGetTime()`.
- **[others]** Check `APT_CheckNew3DS` (guard `osSetSpeedupEnable`) and `CFGU_GetSystemModel`: **`gfxSetWide(true)` fails/crashes on Old 2DS (`CFG_MODEL_2DS`)**.

## Audio (NDSP) and storage / RomFS

- **[others]** Allocate `ndspWaveBuf.data_vaddr` strictly in `linearAlloc()` and flush cache before `ndspChnWaveBufAdd`. Never modify or free a wavebuf while `status` is `QUEUED` or `PLAYING`.
- **[others]** `ndspWaveBuf.nsamples` for PCM16 is **samples per channel (frames)** (`bytes / (2 * ch)`), not bytes; for `DSPADPCM` it is nibbles excluding headers (mono only). Max 24 channels, native rate ~32,728.5 Hz — offload resampling to DSP (`ndspChnSetRate`), not CPU.
- **[others]** In devkitARM, `off_t`/`fseeko` are always **32-bit signed (2 GiB limit)** even with `_FILE_OFFSET_BITS=64`: keep every individual file inside `romfs:/` or `sdmc:/` strictly `< 2 GiB` (or read via `FSFILE_Read` with `u64`). Keep total CIA `< 4 GiB` (FAT32 cap).
- **[ours]** `romfs:/` is strictly case-sensitive (unlike FAT32 SD) — normalize paths to one case and always verify execution directly from the packed RomFS CIA.
- **[others]** Avoid `_IONBF` on small SD reads (use `_IOFBF` 32–64 KiB matching FAT32 clusters); devkitARM `FOPEN_MAX` is only 20 — keep a small fixed pool of open handles. Call `fflush` + `fsync` before `fclose`/`rename` on SD saves, and `ARCHIVE_ACTION_COMMIT_SAVE_DATA` on title SaveData.
- **[others]** The read call itself is expensive, not the amount: read in chunks, keep one shared file instead of hundreds of opens.
- **[others]** Start loading the next section when the screen fades out.
- **[others]** Restart the console after copying over FTP: the HOME menu may crash.

## Speed

The order:

1. Take a log from the console. Azahar measures neither the GPU nor the real CPU.
2. Find out what holds the frame: if `C3D_FrameBegin` waits long, it is the GPU; if not, the CPU.
3. One scene, one starting point, measure before and after; the screenshots must match.
4. No gain: remove the change and add it to the table below.

What usually helps, from most to least:

- **[ours]** use `C3D_ColorLogicOp(GPU_LOGICOP_COPY)` instead of `C3D_AlphaBlend` for all opaque draws and `SRC=ONE, DST=ZERO`: enabling hardware blend forces PICA200 VRAM Read-Modify-Write per pixel and halves fillrate;
- **[ours]** place active textures (<=256 KB) in fast on-chip VRAM (`C3D_TexInitVRAM`) while reserving ~1.2 MB for render targets/blits — otherwise ~4.5 MB of VRAM sits idle while PICA200 thrashes its 4 KB texture cache against slow FCRAM (always follow direct CPU VRAM writes with `__dsb()`);
- **[ours]** preserve the game's native mipmap settings: **never** generate synthetic auto-mipmaps over `O_LEVELS == 1` texture atlases and **never** override `D3DTEXF_NONE` / `GPU_LINEAR` mipmap filtering (doing so bleeds adjacent atlas tiles and causes severe texture flickering on camera/hero movement);
- **[ours]** use a dedicated branchless fast vertex shader (`gfx_fast.v.pica`, ~16 instructions) for unlit single-texture 3D world geometry (~85% of scene triangles);
- **[ours]** use dynamic `800×240` menus / `400×240` 3D gameplay (with ~15-frame debounce) when 3D scenes exceed 60K triangles/frame (crisp UI text + 2× faster 3D fillrate);
- do not draw what is invisible or far away (past fog end, distant fading foliage, sub-pixel clutter), update distant enemies less often **[ours]**;
- do not wait for an extra screen refresh (`C3D_FRAME_SYNCDRAW`) **[ours]**;
- 3D at zero: the GPU draws one eye instead of two **[ours]**;
- prepare the next frame while the GPU draws the previous one **[others]**, we only have an estimate;
- move vertex transformation from the CPU to the shader and keep vertices ready **[others]**;
- bake lighting into vertex colours in advance **[others]**;
- bring fog closer and shorten the view distance when frames are late, then ease back **[others]**;
- hide small objects by their size on screen **[others]**.

Motion smoother than the game's own rate comes from in-between frames between two logic steps. You cannot simply speed up the logic: the whole game would speed up. Match objects by a tag from the game and do not blend across a sudden jump **[others]**.

### Experiments not to repeat

| What was tried | Result | Where |
|---|---|---|
| Exact replacement of a single function that was not the main cost | no gain | ours, XXL |
| Limiting a crowd with a small "already seen" table | almost no help, addresses collided | ours, XXL |
| Reading files ahead | 0.14 ms worse: only 3.5 % of reads are sequential | others, GTA SA |
| Decoding textures on a second core | 0.8 ms worse | others, GTA SA |

## Picture and 3D

- **[ours]** Set the eye viewport again after every change of render target.
- **[ours]** Choose the distance to the screen plane from the depth of the frame; the shift of the far distance is about 3 pixels.
- **[others]** Set the far shift as a fraction of the screen width: then it does not depend on the camera angle. Check the sign of the shift for the scene and for the overlay separately, they are often opposite.
- **[others]** If models shake far from the origin, subtract the camera position on the CPU: the GPU has shorter numbers.

## Code

- **[ours]** Compare a replacement function with the old one on the same data. **[others]** Use millions of random inputs, including NaNs, infinities and overlapping memory blocks.
- **[others]** libctru turns on rounding of very small numbers to zero. If a result differs from the PC in small details, check this first.
- **[others]** For large translated code: `-Os` for everything, `-O2` only for hot files.
- **[others]** Break each translator rule on purpose once and make sure the check notices.
