# Data from a PS2 disc

The PS2 CPU is a MIPS R5900, and the translator `tools/x86aot` does not understand it. But PS2 data is usable if there is a PC program of the same game, even a demo. Checked on Asterix & Obelix XXL 2: the program from the PC demo and levels from the PS2 work in the 3DS emulator.

## Which route to choose

1. **There is a PC program** (a demo, another edition of the same game): take it, and convert the levels, textures, models and sound from the PS2. The cheapest route.
2. **There is no PC program, but the engine is open or reverse engineered:** build the engine for the 3DS and read the PS2 data.
3. **Neither exists:** translate MIPS to C (PS2Recomp and similar). VU, GS and DMA commands will have to be replaced by hand. Before starting, prove on one scene that the 3DS is fast enough.

Before choosing, compare the class lists of both programs (RTTI names are in plain text). What the PC program lacks will not appear in the port by itself: the XXL 2 demo has no boss logic, although their levels are on the disc. Do not give up and do not pass over such places in silence: a missing class can be taken from the PS2 program, see [ps2-code.md](ps2-code.md).

## Order of work

1. Read the table of contents of the image without unpacking it, extract only the data and the program. Do not change the image.
2. Find **levels that exist in both editions**. This is the reference: compare your result with a real PC file, not by eye.
3. Compare the same class of objects by length. The same length is copied as is, a different one has to be worked out.
4. Write a builder that assembles the file again and recalculates all offsets.
5. **A test build for the laptop:** after reading each object, compare the position in the file with the one recorded in the file itself. It names the class and the difference in bytes at once. Without it the error surfaces later as corrupted memory or a freeze.
6. Start each level as the first menu item, several at once, without a window. Then the 3DS emulator and screenshots.

A finished example: `ports/asterix-xxl2/ps2.py` (builder), `ps2rw.py` (textures and models), `ps2snd.py` (sound), `kal.py` (engine files), `check/` (checks).

## Formats

| What | On the PS2 | What to do |
|---|---|---|
| Textures | 4 and 8 bits with a palette, pixels rearranged for fast upload (PSMT4 and PSMT8 as PSMCT) | restore the normal order; in a 256-colour palette swap the groups of 8; stretch alpha 0–128 to 0–255 |
| RenderWare models | chunk `0x510`: DMA and VIF commands for VU1, flag `0x01000000` in the geometry | assemble vertices and strips back into the usual chunk `0x50E` |
| Vertex fields | the stride is set in STCYCL; there are 3–5 fields: position, texture coordinates, colour, normal, weights | do not assume there are four: the fifth field overwrites the first |
| Strip | flag `0x8000` on a vertex means "do not draw this triangle" | cut the strip; take the side from the normals, the PS2 draws both |
| Bones | the bone number is in the low 10 bits of the weight, counted from 1 in steps of 4 | separate the number from the weight, the weights must add up to 1 |
| Sound | PS-ADPCM, 28 samples in 16 bytes | convert to IMA ADPCM; compare duration and noise |

## Traps

- **Extra normals.** PS2 data has normals even when the "has normals" flag is not set. The program allocates memory by the flag, so extra ones corrupt its heap and the failure shows far from its cause. Write strictly by the flags.
- **PC-only fields:** mouse and keyboard buttons, the settings menu, demo captions. An empty reference is not always good enough: if the program shows or hides an object without a check, give it a real but empty object.
- **Tables of different length** (16 buttons on the PS2, 18 on the PC) and lists whose length changes from level to level. Parse by fields, do not insert bytes at a fixed position.
- **Offsets inside objects** ("own position + 5") move too.
- **Menu.** The demo menu is cut down: no "New game" and no loading. The menu from the PS2 disc fitted as a whole, because the program looks up its objects by name. Texts come from the PC edition; compare the numbers of shared strings.
- **The demo starts in the wrong places.** The starting points of levels are in the common game file, and so is their order.
- **Bink films** are read by ffmpeg; there may be several tracks: the first is the background, then speech by language, and they must be mixed. For the 3DS, MPEG-1 400x176 at 25 frames/s and about 1 Mbit/s is enough, decoded by `pl_mpeg`. The port itself shows a story film while the game stands still. Replace films inside game windows (menu, loading, training) with a single frame. Names differ between PC and PS2; match them by object number, not by file name.
- **A missing film file:** the game may ask for it again every frame. There must always be a stub.
- **A still film** (menu background) must not be converted every frame: the menu drops to 4 fps. Give it two or three frames for the whole length; with one or two the game may keep reopening it.
- **Memory for a film.** A film in the middle of a level asks for a large contiguous block when the heap is already fragmented. Keep a reserve taken at the very beginning, and test the film inside a level, not at the start of the game.
- **Films with PS2 buttons** (combos, training): recolour the buttons and repeat them on the bottom screen, see [screen-controls.md](screen-controls.md).
- **Demo program and full data.** Look for fields that are filled in the demo and empty on the disc (for example the start of a "New game"). Time limits have their own section below.
- **A probe must repeat the game's actions completely.** A save triggered by one flag without a location was written, but loading led to the menu. Success is not "the file appeared" but "the same level loaded".

## Demo program: time limits

A demo program goes back to the menu by itself even with full data. Look for this **before** the first build of the full game, not after: short runs do not reach the limit, and the port seems finished.

1. **Permission.** This is a condition of the demo's publisher, not a defect. Remove it only when `python tools/factory.py may lift_demo_limits` says yes and a copy of the full game is named in `factory/permissions.json` (the ports of XXL 2 and Olympic Games were made with such a yes). Otherwise the limit stays, or the route ends. This does not concern disc protection: we never bypass that.
2. **Where to look.** The frame function of the game manager: adding the frame time to a counter and comparing it with a number from the data. There are usually several limits: without input, per session, per save. Check every place that reads each number and every call of the transition "to the menu", otherwise one limit will remain.
3. **How to remove it.** Move the numbers themselves (1e6 s), do not change the game code. First check that memory holds the expected number: another build may have something else at this address. Do not touch a switch in the program that "turns everything off" if it also changes menu transitions.
4. **How to check quickly.** Do not wait eight minutes: in a level, set the counters 5 seconds before the limit and let them pass it. Run the same thing with the old limits next to it: it must go to the menu, otherwise the check proves nothing. The key is `-DLIMIT_TEST`; the file `limit.txt` on the card keeps the old limits.
5. **Public copy.** The removal code is kept separately and does not go there.

| Game | Limits |
|---|---|
| XXL 2 | 20 s without input, 480 s per session, 3600 s in one save |
| Olympic Games | 30 s without input, 360 s per session |

## Demo program: death and the end of the game

Besides time, a demo replaces **transitions**: where the full game restarts a section or offers to save, the demo shows a farewell screen and closes the game. A run without a death will not show this: the full XXL 2 had already been built with this error.

1. Make the probe write the state of the game manager at every change, and **be sure to kill the hero**: fall, lose a battle, lose an event.
2. Find every entry into the farewell state and every "close the game" call. Write down the condition of each.
3. Take the real transition from the PS2 program: the same frame function of the manager, the same change of state.
4. Repeat it with your own wrapper around the frame function. The ready pieces usually remain in the PC program, it is just that nobody calls them.

| Game | Before | After |
|---|---|---|
| XXL 2 | both heroes die (9 → 12): farewell screen and exit | the section reloads from the save point, about 6 seconds |
| XXL 2 | "game finished" (flag `+50:2000000`): farewell screen and exit | state 10: offer to save and play on |
| Olympic Games | the farewell screen comes only by time or by message `0x266A`, which only the demo level sends | nothing to change |
