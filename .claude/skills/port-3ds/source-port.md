# A port with ready code: your own renderer instead of someone else's

For games that already have an open engine (Gran Turismo 4, the GT4 Revisited engine) or someone's port to another console (Burnout 3, a PS Vita port).
The label **[emulator]** means: checked in Azahar; these two games have not been run on a console yet.

## Before you start

- **The licence decides what goes into git.** With MIT, keep your changes as patches. Without a licence, the author's code, derived files and builds are not committed or published until the author allows it. Only your own layer and notes go into git; write the text of a short letter to the author into the notes of the job; sending it is up to the person.
- **Keep changes to someone else's code as rules,** not by hand in a copy: source → script (`patch.py`) → build tree. A rule that did not find its place must stop the build.
- **Decide about the bottom screen and slider 3D at once**, by the table `decisions` of the target pack. In both ports the question came up at the very end. The bottom screen costs little, but 3D draws the scene twice, and that must be planned into the speed.
- Try building all the code for ARM11 before writing the renderer: how many files compiled and why the rest did not.

## Data

- **Prepare it on the PC, not on the console.** The converter turns the game image into files that the GPU takes without rework: vertices, indices, ETC1/RGB565 textures, groups by node. The console only reads the file into linear memory.
- The comparison: a race from your files and a race from the image must match to the bit on the PC.
- Split a large set into three parts and run them side by side: 110 GT4 tracks are converted in 47 seconds.
- Move new files over the old ones instead of keeping two copies: the full GT4 set is 1.5 GB. Look at the free space first.
- An image larger than 4 GB does not fit on FAT32.

## Logic

- **Record a reference on the PC before any change:** position, speed and time of every step. Then compare every build with it.
- An engine that reproduces PS2 floating-point numbers in software is very expensive on ARM11: 23.3 ms per step of six cars against 1.8 ms with hardware numbers **[emulator]**. Make a switch: the exact mode for comparison, the hardware mode for playing.
- The hardware mode is good enough for a race (lap time differs by at most 1.1 %), but recordings of button presses diverge with it. Store replays as car positions.
- In someone else's x86-to-C translation look for lost registers first ([recompile.md](recompile.md)).

## Drawing

- Draw the scene by writing directly into the command list. At Tsukuba with one car the CPU began to spend 4.0–5.7 ms instead of 9.1–12.6 **[emulator]**; the same change included the bottom screen being updated ten times a second.
- Subtract the camera position on the CPU for each node, otherwise the distance shakes.
- Divide the vertex ring: leave its end to the last pass. If that does not fit, the frame is black.
- If 60 frames cannot be held, switch to a steady 30 instead of jumping between the two.

What to check in the picture and how to fix it is in [artifacts.md](artifacts.md).

## A large CIA with the data inside

`makerom` can cut the file short and still return code 0 (it happened: 200 MB instead of 1645, and the build said it was finished).
After building, compare the file size with the sum of the parts from the CIA header; example: `ports/gt4/cia.py`. Test in the emulator with the data folder on the card hidden.
