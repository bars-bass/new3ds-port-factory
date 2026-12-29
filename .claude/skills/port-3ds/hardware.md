# New 3DS hardware and speed

Labels: **[ours]** – checked in this project; **[others]** – described in someone else's port and not checked by us (sources in [sources.md](sources.md)). Rules about shaders and vertices are in [recompile.md](recompile.md), failure symptoms in [problems.md](problems.md).

## Memory

- **[ours]** A CIA gets 124 MB, a `.3dsx` gets 96 MB. Measure memory on an installed CIA.
- **[ours]** Give the normal heap the minimum and linear memory the rest. The GPU reads from linear.
- **[ours]** Do not free a model, texture or buffer that the GPU is still drawing. Put it in a list and free it after the next `C3D_FrameBegin`. The authors of Silent Hill 2, GTA SA and pocketport-anything write the same: this is the most common cause of freezes that happen only on the console.
- **[others]** Flush the CPU cache for vertices and indices before submitting a frame. Azahar has no cache, so stale vertices are visible only on the console.
- **[others]** A cache with a limit of zero silently recomputes everything every frame. Print the hit rate.
- **[ours]** Every limit needs a rule about what to skip. Crashing is not an option.

## Cores and threads

- **[others]** Core 2 on the New 3DS is not always available: P3P3DS writes that it needs the flag `0x2000` in the exheader or BASE-type memory. If refused, work on core 0. `APT_SetAppCpuTimeLimit` opens core 1, not core 2.
- **[others]** Sound, file reading or preparing GPU commands are moved to core 2. Moving does not always speed things up: in GTA SA decoding textures on a second core made it 0.8 ms worse.
- **[ours]** The music thread has a higher priority than the main one. Yield time with a real sleep.
- **[ours]** Return the stack and the ID of every finished thread.
- **[others]** When the game is suspended with HOME, stop the worker threads too: otherwise reading the card disturbs the system.

## Card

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
- **[ours]** place active textures (<=256 KB) in fast on-chip VRAM (`C3D_TexInitVRAM`) while reserving ~1.2 MB for render targets/blits — otherwise ~4.5 MB of VRAM sits idle while PICA200 thrashes its 4 KB texture cache against slow FCRAM;
- **[ours]** auto-mipmap + ETC1/ETC1A4 compress unmipped world/foliage textures (`>=64×64`) and use `GPU_NEAREST` mipmap filtering (no trilinear = half the texel fetches);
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
