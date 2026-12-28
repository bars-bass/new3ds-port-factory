# level-view — static level viewer on 3DS

Displays the static level geometry extracted from the game files and lets you fly the camera around. **This is not a game:** there are no characters, enemies, sky, or gameplay logic. It exists to check rendering, memory, and performance ahead of time.

```bash
for l in 1 2 3 4 5 6; do python -X utf8 tools/kwn2xlv.py gamedata/asterix-xxl/game $l build/xxl/level/$l.xlv; done
bash tools/build.sh level-view
python tools/emutest.py level-view levels.txt --data build/xxl/level
```

On console: place `level-view.3dsx` and `1.xlv`–`6.xlv` in `/3ds/level-view/` on the SD card. D-Pad Left/Right switches levels. The `.xlv` level files are extracted from the game — do not commit them to the repository.

Autotest commands: `level N`, `cam X Y Z YAW PITCH`, `state`, `shot`.

| Level | Triangles | Meshes | Textures | Free out of 46 MB |
|---|---|---|---|---|
| 1 Gaul | 149,038 | 663 | 165 | 31 MB |
| 2 Normandy | 293,022 | 1,391 | 413 | 14 MB |
| 3 Greece | 241,602 | 1,075 | 251 | 22 MB |
| 4 Helvetia | 386,890 | 1,205 | 331 | 18 MB |
| 5 Egypt | 336,635 | 1,056 | 380 | 24 MB |
| 6 Rome | 73,550 | 350 | 90 | 38 MB |

The entire level is loaded at once with all sectors. The heaviest measured frame is Greece: 732 meshes and 175k triangles. That is a lot for a New 3DS: the game likely culls sectors instead of drawing everything at once, which needs to be replicated. **Never run on console**, real speed is unknown.

Not implemented: sky, skinned meshes (27 bones), particles, fog, animated textures, accurate blend modes.
