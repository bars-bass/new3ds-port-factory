# Autotests

`python tools/emutest.py platform-test smoke.txt` launches the port in an isolated copy of Azahar. The app runs the script from the SD card on its own and writes logs and screenshots to `build/shots/`.

| Command | Action |
|---|---|
| `level N` | start level N |
| `press BUTTONS FRAMES HORIZ VERT` | hold buttons (bitmask as in `hid.h`: A=1, B=2, X=1024, Y=2048) and circle pad |
| `mod N 0/1` | disable or enable a mod |
| `menu BUTTONS`, `touch X Y` | menu input |
| `tp X Y Z`, `hurt 1` | teleport hero, knock them down |
| `state` | log current state |
| `shot` | capture both screens |
| `#! field op number` | assert against the last `state` (`=`, `>`, `<`) |

Emulator frame rate says nothing about performance on a real console.
