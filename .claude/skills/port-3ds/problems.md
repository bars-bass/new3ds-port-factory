# Problems of the previous port and what to do about them

Collected from the port of Asterix & Obelix XXL, 24–26.12.2026. Read it all before a new port; on a failure, search by symptom. Add a new problem here as soon as its cause is found.

"Not checked on the console" means: it works in the emulator, a human has not confirmed it on the device yet.

## Before the first run on the console

1. Check the copy of the game: disc protection, text language, voice language, what Windows Defender says.
2. Read the GPU documentation and go through the drawing code with this list.
3. Turn on the log on the SD card, the freeze watchdog and the crash address on the bottom screen.
4. Set up delivery of changes through a Luma override. The full CIA is installed once, by a person or, with `write_to_console`, by the agent over FTP.
5. Keep `xxl.elf` next to every build you hand over.
6. Lay the buttons out as on Nintendo and label what to press in every window of the port.
7. Count the free space on the SD card before copying: the CIA file, plus the same amount again for the installed game, plus the data folder. ftpd does not report free space, so the free space has to come from the console's own screen or from the first large file that gets through; without `write_to_console` this step does not exist. A full card looks like a broken connection: small files are written, large ones stop with reply `426` and stay at 0 bytes. Do not retry; write down how much is missing and go on in the emulator.
8. To check a copied file, read only its last megabyte (`REST`). Aborting a download in the middle breaks the ftpd connection.
7. Show a loading screen. People take a black screen for a freeze.
8. Check exiting through HOME.
9. Send the robot through all levels in one run, then through each mod.
10. With `write_to_console` and a console at hand run the very first frame there without waiting for a finished game. Without it go on, and write "emulator only".

## Copy of the game and protection

| Symptom | Cause | What to do |
|---|---|---|
| The game closes after the menu: "An installation Error occured" | the disc protection waits for its driver | do not bypass the protection, look for an edition without it; carry on with the other parts of the port |
| Numbers in the level headers make no sense | the protection distorted them | do not adjust them, take another copy |
| Windows Defender complains about the game file | someone changed the file before us | do not read or run this copy |
| Folders of five languages are identical | the edition has one language | compare MD5, mark the extra language entries in the menu |
| Russian text, English voices | it was released that way | recognise a few lines before promising anything about voices |

## GPU

| Symptom | Cause | What to do |
|---|---|---|
| The console stops while loading a section, the emulator does not | model memory was freed while the GPU was still drawing the previous frame from it | free it after the end of the frame; the log shows how much was waiting. Not checked on the console |
| Runs in the emulator, black screen on the first frame on the console | a shader output is written partly or twice | write all of `xyzw` exactly once |
| The console stops at the first complex draw call | the vertex attributes do not add up to its stride | cover the extra bytes with padding |
| The console stops at random places | NaNs got into the commands | check numbers before submitting |
| The texture on a model stands still or slides, without errors | `picasso` expands an incomplete set of letters in its own way: writing `r2.zw` from `k.yx` reads `yxxx`, so the shift is multiplied by 0 | when writing to `zw` in `picasso`, give all four letters, for example `k.yyyx`; check on a scrolling texture |
| Crash when switching shaders | a shader that citro3d considers current was deleted | bind another one before deleting |
| Read at `0x0000000C` / crash when unbinding a texture | `C3D_TexBind(1/2, NULL)` in citro3d 1.7.1 reads `tex->param` without checking for `NULL` | keep a shared 8×8 white VRAM texture (`white_`) and bind it instead of `NULL` |
| Solid black screen switching `800×240` → `400×240` or in 3D (zero errors in log) | `C3D_RenderTargetSetOutput(eye_[2], GFX_TOP, GFX_LEFT)` unlinks `eye_[0]` from the top screen | re-call `C3D_RenderTargetSetOutput(wd_ ? eye_[2] : eye_[0], GFX_TOP, GFX_LEFT, XFER)` on every mode switch (`wd_`/`st_`), when clearing `gfx_hold`, and on exit from video/film |
| Real console hangs on the very first 3D/2D frame right after D3D init (XXL 2) | 4 PICA200 hazards: 3 identical `C3D_RenderTargetClear` calls before first draw; `normN=1` with no normal attribute (`rsq(0) = +INF`); `ALPHAARG` sampling unbound `TEX0`; **D3D9 `XYZRHW` with `pos.w == 0` → `rcp(0) = +INF` → `0 * +INF = NaN` in `gfx_pica.v.pica` hard-locks real PICA200 (Azahar silently drops `NaN`)** | deduplicate `Clear` before first draw; only set `normN` when `hasnorm && (anyGen || nLights > 0)`; check both RGB and `ALPHAARG` when `!tex[n]`; **guard EVERY `rcp`/`rsq` in `.v.pica` with `max` + `eps` (in `src1`!) and treat `pos.w <= 0` as `1.0`**; fire GPU watchdog at 5 s on `plat_at == 1 || plat_at == 2` with `fsync` |
| `GPU_ETC1` video or texture scrambles into repeating vertical stripes/scanlines on real 3DS, while Azahar looks perfect (Burnout 3) | manually building `C3D_Tex` (`memset` + `t->fmt = GPU_ETC1`) omitted mandatory hardware flag `GPU_TEXTURE_ETC1_PARAM` (`BIT(5)`) in `t->param` — PICA200 decodes ETC1 tiles with broken swizzle, while Azahar ignores `BIT(5)` | always set `t->param = GPU_TEXTURE_MODE(GPU_TEX_2D) | GPU_TEXTURE_ETC1_PARAM` for `GPU_ETC1` (or initialize via `C3D_TexInitWithParams`) |
| Real 3DS hangs on movie switch or texture upload (Burnout 3 `_FEMain.etv`) | calling `GSPGPU_FlushDataCache` / `DSP_FlushDataCache` / `C3D_TexFlush` from worker/reader threads (Core 1/0) concurrently with the GPU thread (Core 2) races on `libctru`'s single non-thread-safe `gspGpuHandle` IPC session; calling `GSPGPU_ReadHWRegs` in the watchdog then blocks before logging | flush caches from any thread via direct `svcFlushProcessDataCache(CUR_PROCESS_HANDLE, ...)` instead of `GSPGPU_FlushDataCache`; in the watchdog, print and `fsync` **before** calling any `GSPGPU_*` IPC |
| Real 3DS hangs GPU thread on loading screen (frame 4, Burnout 3), while Azahar passes | missing cache flush on dynamic `linearAlloc` buffers (`ring[]`/`glBufferData`), uninitialized fixed attributes, unguarded `rsq`/`rcp`/`lg2`, OR custom raw PICA200 command lists omitting `GPUREG_GEOSTAGE_CONFIG2 (0x0253, mask=1)=1/0` around `GPUREG_DRAWARRAYS`, trailing vertex stride padding, fixed slots for all shader inputs (`v0..v3`), `GPUREG_ATTRIBBUFFERS_LOC`, or `GPUREG_FRAMEBUFFER_FLUSH`/`INVALIDATE`/`EARLYDEPTH_CLEAR` on FBO switch/frame end | flush EVERY CPU-written `linearAlloc` buffer (`svcFlushProcessDataCache` directly to avoid `gsp::Gpu` IPC contention across cores); init all 12 fixed attribs via `C3D_FixedAttribSet`; guard `rsq`/`rcp`/`lg2`; match `libcitro3d` `C3D_DrawArrays`/`C3D_DrawElements` bit-for-bit (including `0x0253=1/0`, trailing stride padding, all shader inputs bound, explicit FB flush/invalidate + `C3D_FrameSplit(GX_CMDLIST_FLUSH)`); keep a lightweight watchdog with `fsync` even in release builds |
| Environment walls, floors, or decals flicker and overlap when moving the camera or hero (steady when standing still, Olympic) | two causes: (1) culling by AABB depth-axis extent (`zr`) drops flat surfaces facing the camera; (2) synthetic auto-mipmaps (`automip`) on `O_LEVELS == 1` textures + forced `GPU_NEAREST` mipmap ignoring `D3DTEXF_NONE` (`!s[7]`) bleed neighboring tiles inside texture atlases and snap mip levels harshly on movement | never cull by `zr`; **never generate synthetic mipmaps on `O_LEVELS == 1` textures or override `!s[7]` / `GPU_LINEAR` mipmap filtering**; emit `__dsb()` after direct CPU writes to VRAM textures and keep shader bool uniforms synced when switching shaders |
| Offscreen FBO texture or mid-frame clear/transfer corrupts frame or hangs PICA200 | `citro3d` batches P3D commands until frame end, so sampling a just-rendered FBO or clearing mid-frame executes out of order | call `C3D_FrameSplit(0)` before sampling a freshly rendered FBO or doing mid-frame clears/transfers; never bind the same texture as target and sampler at once |
| `C3D_TexInitVRAM` / `C3D_RenderTargetCreateFromTex` returns `NULL` despite free VRAM | 6 MiB VRAM is split into two independent 3 MiB banks (`Bank A`/`B`) and one bank is full/fragmented; or non-PoT texture / mipmap smaller than `8×8` | keep color and depth in opposite banks, check `NULL`/`false` with FCRAM fallback; all textures must be PoT `[8..1024]` with `maxLevel <= C3D_TexCalcMaxLevel(w, h)` |
| 4–6 FPS in 3D on console (240 ms GPU) while Azahar shows ~25–30 FPS (Olympic) | `C3D_AlphaBlend(ONE,ZERO)` enables VRAM RMW; 0% textures in VRAM; 35-instr branching shader; 800×240 in 3D | `C3D_ColorLogicOp(COPY)` for opaque; VRAM textures (~1.2 MB reserved); `gfx_fast.v.pica`; dynamic `400×240` 3D / `800×240` UI (without forcing synthetic mipmaps on `O_LEVELS == 1` atlases!) |
| Invisible walls on a track/level (car or player hits empty air, GT4) | auxiliary scene slots (`kSlotGadgets` cones/boards, `kSlotAfter`) were skipped during conversion, or glowing fork-blocking arrows use CLUT animation whose static base palette has `alpha = 0` | export every collidable object slot (ground-aligned to the track/level) and evaluate CLUT animations during conversion (bake the brightest opaque frame or animate palettes); verify physical barriers match visible geometry |
| Spectators, crowds, flags, and signs are frozen static (GT4) | the converter baked only the static base pose of the world without evaluating scene animation scripts/keyframes (`MDLS`, etc.) | never freeze world animations as a shortcut: export animated nodes into a compact deduplicated format (`int16` quantized positions, shared attributes/indices + LZ4) and run the original scene scripts live on 3DS |
| The 3D picture falls apart | the eye viewport was lost after changing the target | set the viewport again after every `C3D_FrameDrawOn` |
| 3D is too deep, near objects are doubled | a fixed distance to the screen plane | choose it from the depth of the frame; the far shift is about 3 pixels |
| Black bars at the sides | the game draws 4:3 | widen the camera view in the game itself instead of stretching the picture; keep the overlay in the middle, menus and title screens at full width ([screen-controls.md](screen-controls.md)) |
| Parts of the picture disappear in a heavy scene | the space for the frame's vertices ran out | additional chunks of memory |
| The program stops in a huge crowd | the command list is full | watch what is left and do not draw the excess |
| Textures do not fit | there is less GPU memory than normal memory | give the normal heap the minimum and linear the rest; do not keep vertices in game memory after submitting them |
| The picture is upside down and the check does not see it | it was tested with a single colour | use a picture with four different corners |
| Stutter where new effects appear | a debugging probe was left on | turn it off right after the search |
| The frame is late although the CPU is free | `C3D_FRAME_SYNCDRAW` waits for the next refresh | do not wait when the frame is already late |

## Buttons and camera

In detail and with the order of checks: [screen-controls.md](screen-controls.md).

| Symptom | Cause | What to do |
|---|---|---|
| The second stick moves the camera the wrong way | with a PC gamepad the game turns the camera, not the view | `cam_flip()`: a separate sign for each axis and each camera view |
| First-person view broke after the fix | the sign was changed for the whole game | recognise the current camera and change the sign only for it |
| The game asks to press ENTER, ✕ or button 4 | hints from another device in text, letters or video | check all four places from `screen-controls.md` |
| Buttons are silent in a level during a test | the title screen was skipped and no gamepad was chosen | press a button on the title screen first (`-DGOTO_AT=44`) |

## Memory, threads, freezes

| Symptom | Cause | What to do |
|---|---|---|
| Not enough memory in a `.3dsx` | such a program gets 96 MB, a CIA gets 124 MB | measure memory on an installed CIA; if that is short too, use the lean mode (`LEAN`) |
| Loading a level hangs forever | a background read finished at once and called the game inside a lock | answer "still reading" and finish later |
| Crash in the first frame of a level, a CPU flag is lost | a number from data was taken for a function address, so a real function was cut in two | translate through `build2.py`, do not trust lone numbers |
| Freeze after hundreds of loads | the stack and ID of threads were not returned | free them on exit; check with a long run |
| The console crashes and the emulator is silent | the game reads an empty address | search for `unmapped` in the emulator log; keep a page of zeros at address 0 |
| Stuttering sound, frozen film, live frame | the music thread has a lower priority than the main one and gets no time | raise its priority, make "yield" a real sleep |
| Freeze in a crowd, the address is inside a list walk | the list closed on itself: the pool ran out of slots | do not move an entry if the pool is empty |
| Freeze in animation code | garbage in a field that was never filled | zero everything the skipped function used to fill |
| Crash on the first frame of a new enemy | its first update was skipped | always update new objects |
| Real ARM11 Data Abort reading binary packs/structs (Azahar stays silent) | ARMv6K multi-word & VFP instructions (`LDRD`/`STRD`/`LDM`/`VLDR`/`VLDM`) always fault on unaligned addresses (`-O2` merges adjacent loads) | never cast arbitrary `uint8_t*` pointers to `float*`/`double*`/`uint64_t*` — copy via `memcpy` into aligned locals |
| File `>= 2 GiB` in RomFS/SD wraps or fails to seek | devkitARM `off_t`/`fseeko` are always 32-bit signed even with `_FILE_OFFSET_BITS=64` | keep every file `< 2 GiB` or read directly via `FSFILE_Read` with a `u64` offset |
| Works from SD but fails with `ENOENT` in self-contained CIA (`romfs:/`) | `romfs:/` is strictly case-sensitive (unlike FAT32 on SD) | normalize all filenames and runtime lookup paths to one case and always test the packed RomFS CIA |
| Static, silence, or crash in NDSP on real 3DS (Azahar plays cleanly) | PCM buffer not in `linearAlloc` or missing `DSP_FlushDataCache`, or `nsamples` passed bytes instead of frames, or buffer modified while `QUEUED`/`PLAYING` | allocate `data_vaddr` with `linearAlloc` + flush cache; `nsamples = bytes / (2 * ch)` for PCM16; touch wavebufs only when `DONE`/`FREE` |
| C-Stick / ZL / ZR work in `.3dsx`/Azahar but are dead in installed CIA | `.rsf` is missing `ir:rst` in `ServiceAccessControl` | always list `ir:rst` and `cfg:u` in `.rsf` `ServiceAccessControl` |
| Black screen/crash on Old 2DS with `800×240` wide mode (`gfxSetWide(true)`) | Old 2DS (`CFG_MODEL_2DS == 3`) does not support `800×240` wide mode | check `CFGU_GetSystemModel(&model)` and forbid `gfxSetWide(true)` on `CFG_MODEL_2DS`; check `APT_CheckNew3DS` and show a clean message on Old 3DS |
| The function is called but the replacement has no effect | the call and the function are in one object file | replace through `NAT`, not `--wrap` |

## Sound

| Symptom | Cause | What to do |
|---|---|---|
| Rustling, "old radio" | the game overwrites the part of the buffer being played: the port reported the write position with a margin | the write position equals the play position |
| One piece repeats | the game did not supply data in time | fade out and wait, do not repeat old data |
| No sound at all | the console has no `dspfirm.cdc` | the port shows it on the screen, and the README says it: Rosalina, Dump DSP firmware |
| Russian voices do not turn on | the language choice in the game is not linked to the mod | link it to the game's own language entry |
| Voiceovers or streamed music stutter intermittently during gameplay (Olympic) | main thread holds the global game lock (`gil_`) across `C3D_FrameBegin(0)` and `vsync()` (starving streaming threads & `snd_tick` for 15–25 ms per frame), while a 40 ms NDSP ring with `DSP_FlushDataCache` IPC leaves no margin for RomFS/LZ4 speech reads | release `gil_` around `C3D_FrameBegin(0)` and `vsync()` on the main thread; bump NDSP wavebuf ring to ≥60 ms (`6×10 ms`); flush PCM wavebufs with `svcFlushProcessDataCache` instead of `DSP_FlushDataCache` |

## Console, installation, exit

| Symptom | Cause | What to do |
|---|---|---|
| An update as a separate CIA installs but does not start | cause not found, the right ID in the access rights did not help | deliver it as a Luma override |
| The last lines are missing from the log | the write did not reach the card | `fsync` once a second |
| A new game overwrites the saves of an old one | shared ID and folder | its own ID, name and folder in `games.py` before the first build |
| Fix appears not applied after reinstalling a new CIA (GT4) | a stale Luma override `code.bin` remained in `/luma/titles/<TID>/` — Luma3DS always boots the override over the installed CIA | delete or update `/luma/titles/<TID>/code.bin` and `exheader.bin` whenever reinstalling a full CIA, and verify the `build=` version in `updater.log` / `log.txt` |
| A change seems not to have been applied | the log has no build date | write the program's build date as the first line |
| The close dialog in HOME hangs | no `aptExit` and `__system_retAddr` | the exit order is in [recompile.md](recompile.md); not checked on the console |
| The human does not know what to press | a port window without a hint | label the buttons and set a default choice |
| "Why is X confirm?" | the original layout | A and B in menus, in a level B is jump and A is attack |
| In a new game the buttons are the same in menus and levels | the "is a menu open" addresses come from the previous game | find the field again: a PC build with `-DKAL_PROBE`, a scripted pause, see what changed in exactly that second; check the "back" button by pressing it, in Olympic Games it is 2, not 3 |
| The console does not answer at its FTP address | the address changes | look it up on the console's screen or in the router's list; nobody at hand: go on in the emulator. The log is erased on every start, read it before the next one |
| Wi-Fi auto-updater fails on real 3DS with `connect so_err=-26` | in `libctru`, `getsockopt(SO_ERROR)` writes raw `soc:U` negative codes (`-26` = `EINPROGRESS`, `-7` = `EALREADY`, `-6` = `EAGAIN`, `-38` = `EISCONN`), not POSIX `errno` | loop non-blocking `connect()` with a `svcGetSystemTick()` deadline, treating `0`/`-38`/`EISCONN` as connected and `-26`/`-7`/`-6`/`EINPROGRESS`/`EALREADY`/`EAGAIN` as in-progress |

## Mods

| Symptom | Cause | What to do |
|---|---|---|
| A mod does not load | the editor's own file format or another extension | work out the header first, then fix the loading |
| Lines of the mod are in the wrong language | the mod's files override the voices | remove other speech folders when building |
| A level does not fit in memory | the mod was made for PC | lighten models and textures, keep the full copy |
| Very slow in a crowd | hundreds of enemies in view | update distant ones less often, do not draw hidden ones; first count how many there really are |
| Limiting the crowd hardly helps | the "already seen" table is small, addresses collide, enemies are "new" every frame | log the reasons for skipping the rule; make the table 4–8 times larger than the number of entries |
| A fast replacement of a function gave nothing, there are no comparison lines | the game picks another function through a pointer | find what is stored in the pointer and replace that one |
| An exact replacement without a gain in speed | it was not the main cost | measure and remove it, do not collect extra code |
| Saves of different mods disturb each other | a shared folder | a folder of its own for each campaign |

## Working on this computer

| Symptom | Cause | What to do |
|---|---|---|
| Files ended up in `C:\c\…` | `MSYS_NO_PATHCONV=1` before a script | do not set this variable before scripts with `/c/…` paths |
| PowerShell inside Bash loses conditions | the shell eats the quotes | call PowerShell as a separate tool |
| Line endings or letters got damaged | an edit without an encoding | open with `encoding='utf-8', newline=''` |
| `build/xxl-new` changes `build/xxl` | a hard link to `winapi.c` | break it before `gen.py` |
| The emulator disturbs someone watching a film | its window and sound | only `emu.py` and `emutest.py` |
| The log ends without `done` although there was no failure | other runs were going at the same time and the launcher closed the emulator early | repeat this run alone; if it is clean, the load was to blame |
| One change broke another | two people work in the folder | do not remove other people's changes, look at `git diff` before writing |
| The game freezes permanently mid-level (especially during audio changes) | two threads acquire two locks in opposite order | lock-order deadlock guard (`loop_`, `back_` in `common/win32/kernel.c`, verified with `-DLOCKTEST`, static check via `tools/locks.py`) |

## Compressing game data

Compress the port's data **by default and without loss**, then check whether loading became slower.

1. First count by file type what compresses at all. Leave sound, video and already compressed pictures as they are, and any file that shrinks by less than 5 %.
2. LZ4 (BSD-2) packs less than zlib and zstd, but unpacking is almost free. A file that is loaded whole is one block, unpacked in place in the same buffer
   (`LZ4_DECOMPRESS_INPLACE_MARGIN`, less than 1 % of extra memory). A file that is read in pieces is a row of 64 KB blocks with a table of their ends, and reading is transparent: `ports/burnout3/source/pack.c`.
3. File names stay the same, a packed file is recognised by the mark at its start. The same program must still load old unpacked data.
4. Unpack every file right after packing and compare it byte by byte. Do not drop "unused" data until both the log and the code show that it is unused.
   In Burnout 3 the game's old decoder also read the sound that was cut out, and the title screen hung for some songs. Two races did not show it, the run over all tracks did. Keep a margin equal to the buffer size, not a guess.
5. Measure the same things before and after: loading, frame time, long frames, free memory. Always in the emulator, and on the console as soon as the game runs there: write the reading and unpacking time to the log.
6. If it became slower, leave those files unpacked. Then the robot goes through everything on the packed data.

| Game | Before | After | Loading in the emulator |
|---|---|---|---|
| GT4 | 1555 MB | 737 MB | track models 3.6–5.0 s -> 2.2–2.6 s |
| Burnout 3 | 4066 MB | 2930 MB | the same, frame times too |
| Asterix XXL / XXL 2 / Olympic | 1638 / 653 / 1266 MB | 1241 / 529 / 879 MB | same 55–60 fps in emulator, 0 crashes (`tools/squeeze.py`, `common/win32/pack.c`) |

Traps: a temporary file with a replaced extension (`with_suffix('.tmp')`) is the same file for `a.etv` and `a.xmv`, so threads spoil it for each other: append `.tmp` to the full name.
There is no ready tool that compresses an already installed game on the console: only Azahar understands `.zcia` and `.zcci`.

## What we do not know yet

- Speed on a real console, by level and in a crowd.
- Why a separate CIA with an update does not start.
- Whether the fix for exiting through HOME helped.
