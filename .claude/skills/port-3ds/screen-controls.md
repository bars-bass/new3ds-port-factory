# Screen, buttons and the second stick

Mandatory for every port: the owner's request of 27.12.2026. Check on screenshots before a release.

## The whole top screen: 400×240, no black bars

- **World:** widen the camera view from 4:3 to 5:3 instead of stretching the picture. Do it at once, not as an option "for later". In RenderWare this is half of the camera view (`+68`, its inverse at `+70`): change it before `_rwCameraSync` and restore it after.
- **Texts and gauges in a level** are drawn by a separate camera. Do not stretch them, keep them in the middle 4:3. Recognise the overlay camera by its 1:1 view: the "perspective or not" flag is the same for all cameras in Asterix.
- **Menu, title and loading screens** use the full width. Black bars are more noticeable there than a slight stretch.
- **4:3 films:** if there is a frame or empty space at the edges, crop the top and bottom to 5:3, otherwise stretch. Do not crop wide films (2.35:1): they have their own bars at the top and bottom.
- A wider view means more objects in the frame. Measure the speed on one scene with a 4:3 and a 5:3 view and write the difference into the README. In Olympic Games it was 22.1 and 20.7 fps in the emulator. Confirm with a screenshot that the 4:3 run really has bars: the setting in `screen.txt` is read only in `play` mode.
- Check the edges of the frame: the game may not draw what was off screen in 4:3.

## 3DS buttons wherever the game mentions buttons

Search in all four places, not only in the text:

1. **Texts:** "Press ENTER", "press ✕", key names in the settings.
2. **Tags in the text** that the game replaces with an icon (`#£_…_#`, U+E00n). Check which icon belongs to which button by pressing it, not by the order of numbers.
3. **Picture fonts:** another gamepad's buttons are drawn right in the letters. Redraw the letters, do not change their size.
4. **Films:** PS2 buttons inside the video. Recolour them in the frame and **repeat them large on the bottom screen** while the film runs: next to the film lies a `.txt` with the title, the buttons in order and what to press afterwards. The game itself knows nothing about this, so look through all films as sheets of frames.

Convert by action, not by the position of the button: □ "attack" on the PS2 is A for us, ✕ "jump" is B, ○ is Y, △ is X. Compare a combo from a film with the text of the same game and with the port's layout.

## Menu or level

There are two layouts, so the port must know what is on screen now. The overlay in a level depends on the same flag.

- Take the flag from the state of the game manager and the pause clock, not from a random field that "changed at the right time" in a probe. In Olympic Games a field found on the demo was always 0 on levels from the disc, and the menu layout silently worked in the level.
- **After changing the data or the program check the flag again:** a log in a level, in pause, in the menu and in a cutscene, then a screenshot 0.35 s after B and after A (`-DPAD_SEQ` takes them itself: `hit_NN`).

## The second stick (C-stick)

- Rule: stick right means look right, stick up means look up.
- **Check both axes separately and in every camera view** (normal, first person, aiming). The direction may differ: in XXL 2 the normal camera turns the wrong way on both axes while first person is right; in the first XXL and in Olympic Games only sideways is wrong. One sign for the whole game breaks one of the views.
- One function per game sets the direction: `cam_flip()` – 1 sideways, 2 up and down.
- The bottom-screen menu has a "Camera" entry: normal, inverted up/down, as in the original. Tastes differ, let the player choose.
- The check: `-DPAD_SEQ` and the signs `> < ^ v` in `seq.txt` with pauses between them; compare the screenshots before and after. **A picture that stands still is not "right" but "not checked"**: the camera may be fixed, no gamepad may be chosen, or `screen.txt` may be set to the "keys" mode.
- If you jumped into a level past the menu, the buttons may be silent: the game picks the gamepad on the title screen. Press a button there first, then jump.

## UI text readability (400×240 / 320×240)

Mandatory (owner's request of 29.12.2026):

- The New 3DS top screen is **400×240** (bottom screen 320×240). PC/PS2/Xbox UI text designed for 640×480+ often collapses into an unreadable smear of pixels when naively downscaled.
- Before any release, **visually inspect emulator screenshots** of the main menu, pause menu, settings, save/load screens, dialogue/prompts, and in-level HUD. Never rely on logs alone.
- Unreadable pixel-mush UI text is a release blocker. Fix it by scaling up text/UI elements, adjusting font texture filtering/mipmaps, redrawing or replacing tiny bitmap fonts, or mirroring critical fine text cleanly on the bottom screen.

## In-game image sharpness without losing FPS (2D 800×240 wide mode, mipmaps, filtering)

Mandatory (owner's request of 29.12.2026):

- **True 2D `800×240` wide mode (`gfxSetWide(true)`):** the New 3DS top screen physically has 800 horizontal pixels. Whenever the 3D slider is at zero, render a single `800×240` frame instead of pixel-doubling `400×240` — this doubles horizontal sharpness for both 3D geometry and fine text at the same CPU and vertex cost (one pass instead of two eyes). Automatically switch back to stereoscopic `400×240` per eye as soon as the 3D slider is raised.
- **FPS check and toggle:** GPU fillrate doubles in wide mode. When the port is CPU-bound (GPU < 3–4 ms), `800×240` is free; for fillrate-heavy scenes, measure real hardware FPS and provide a quick bottom-screen toggle (**"Sharp 800×240 (2D)"**).
- **Mipmaps and hardware filtering:** generate mipmaps with `GPU_LINEAR` filtering and a mild negative `LOD bias` (`-0.25 .. -0.5`) for 3D world textures to eliminate distant shimmering/pixel-mush at zero FPS penalty.
- **No ETC1 on text, UI, or sky gradients:** keep fonts, icons, and smooth gradients out of ETC1 (`RGBA8`, `LA8`, `RGBA4`, or dithered `RGB565`).
- Follow the polish bar of top native 3DS ports (e.g., `EstebanPdN`): sharp presentation, legible fonts, offloading dense UI to the bottom screen when helpful, and custom Home Menu banners/icons.

## Home Menu icon and banner

Mandatory (owner's request of 29.12.2026):

- **Never use** raw gameplay screenshots (especially with timers or HUD) or bare abbreviation placeholders on a flat background (`B3`, `XXL`, `GT4`).
- Create **dedicated, properly composed** assets for every port:
  - **Banner (`256×128`)** — recognizable cover art and game logo with clean framing and no clipped letters;
  - **Icon (`48×48`)** — a dedicated square composition (bold emblem, logo, or character art legible at 48×48 on the Home Menu), not a blind center crop of the banner;
  - **Full title** in SMDH (e.g., `Asterix & Obelix XXL 2`, `Burnout 3: Takedown`, `Gran Turismo 4`), never shortened codes.
- Visually inspect the generated `banner.png` and `icon.png` before packing the CIA.

## Self-contained CIA packaging (no SD "forwarder" shortcuts)

Mandatory (owner's request of 29.12.2026):

- Pack all game assets (losslessly compressed) **directly inside the `.cia` (`RomFS`)**, so the user can install and cleanly uninstall the entire game in one step via FBI (`Delete Title and Ticket`). Keep only saves, settings, and logs on the SD card under `/3ds/<game>/`.
- A "shortcut CIA + separate asset folder on SD" layout is allowed only as a last resort when compressed assets physically exceed the 4 GB FAT32/NCCH size limit — and in that case, explicitly warn the user and document the exact SD asset folder path to delete when uninstalling.
