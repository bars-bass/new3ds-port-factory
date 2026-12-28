# Picture faults: check every level and fix them

Rule: a port counts as playable when **every** level has been photographed and looked at, not one lucky level. On the 95 tracks of GT4 this found faults that were not visible on the first fourteen.

## How to check

1. One run goes through all levels in a row and takes a picture of each after a few seconds of play, not at the start. Examples: `SWEEP=track,track` in `ports/gt4/play.py`, `ports/burnout3/tracks.py`.
2. The log answers for memory and errors, the picture for the image. You need both: "0 errors" also happens in a run that got stuck in a menu.
3. Put the pictures on a sheet with the number and name of the level; open suspicious ones at full size.
4. Explain each spot first, then fix it. Not everything strange is a fault: a grey rectangle turned out to be the back of a road sign, a black dome was a rival's roof, a white track was snow. Compare with the formula in the game's source.
5. After a fix, photograph the same spot and several more levels: the change affects all of them.
6. If the fix did not help, write that down; do not count the spot as fixed.

Run a long sweep in the background and fix what is already found meanwhile. A running emulator reads the game files: do not replace them until it has finished.

## Symptom, cause, fix

Checked on emulator screenshots, not on the console.

| Symptom | Cause | What to do |
|---|---|---|
| Sky in squares, green and purple spots, a seam | ETC1 breaks smooth gradients | store the sky in RGB565 with a dithering pattern; there are few such files, so it costs little space |
| A distant mountain looks "inside out" | the background is drawn without depth and two-sided, the order of parts is random | draw the background with depth, then reset depth with a full-screen rectangle and draw the world on top |
| Distant hills are almost black | the background is drawn separately and without fog | compute fog for the background too; if the background was shrunk towards the camera, rescale the fog density by the same factor |
| Small letters lose their strokes, "i" is invisible | the text is made for 640×480, the texture has one size, and a narrow letter falls between screen pixels | place letter edges on whole pixels, the narrowest letter is one pixel wide; add a half-size texture |
| Masts, wires and trees are reduced to single dots, forests look torn | the game uses an alpha threshold of 254 together with blending: the PS2 still draws pixels below the threshold, but without depth. The port treated the threshold as a cut-out | for such parts use blending, a low threshold (32) and far-to-near order |
| Foliage and fences thin out with distance | the share of opaque pixels drops when the texture is shrunk | for each size raise the alpha until the share matches the original texture |
| A model is stretched across the screen | its matrix or vertices are corrupted, often by a stray memory write | find who writes there instead of hiding the model |

If the background is beyond the far plane, it is shrunk together with its distance by the same factor: the screen shows the same thing. The GT engine itself does this.

Look for the common cause first instead of fixing one spot. At Suzuka I took dots in the sky for the remains of the Ferris wheel and made a special rule for it. It did not help: it was a mast, and the same lost flag was spoiling trees on every track.
