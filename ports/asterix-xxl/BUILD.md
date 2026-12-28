# How to build Asterix & Obelix XXL for New 3DS yourself

One command: your game disc goes in, `xxl.cia` comes out. No AI agent required.

> **Current status.** With a TAGES-protected Akella disc, the port reaches the disc check ("Module 50279") and stops — DRM is not bypassed. With a compatible DRM-free `GameModule.elb`, the port runs in Azahar (`xxl.3dsx` and `xxl.cia`, New 3DS 124 MB mode) through menus, loads and renders levels 1–6 with zero texture allocation failures, and accepts gamepad and C-Stick input.

## Requirements

- Your own 2003 PC disc or its ISO image.
- New Nintendo 3DS or New 2DS with [Luma3DS](https://3ds.hacks.guide/) and FBI. Original 3DS/2DS models lack enough RAM and CPU speed.
- Windows 10/11 PC with 6 GB of free space. Linux also works (see below).
- [Python](https://www.python.org/downloads/) 3.11 or newer (3.12 for `--voice`). Check "Add python.exe to PATH" during installation.
- [devkitPro](https://devkitpro.org/wiki/Getting_Started) with "3DS Development" selected. Tested with devkitARM r68, libctru 2.7.1, citro3d 1.7.1, picasso 2.7.2.

The script downloads everything else automatically: Python packages, `makerom`, and `bannertool`. On Linux, `makerom` and `bannertool` compile from source in about a minute. Versions are pinned and SHA-256 verified.

## Building

Open a terminal in the repository root and run:

```powershell
python ports/asterix-xxl/build.py C:/path/to/disc.iso
```

You can pass a drive letter such as `D:/` instead of an ISO. Mount BIN/CUE, MDF, or NRG images as a virtual drive or convert them to ISO first.

Output file: `build/release/xxl.cia` (~530 MB). If interrupted, re-run the command to resume. Once the game is unpacked, you can omit the ISO argument.

| Flag | Effect |
|---|---|
| `--check` | only verifies that required tools are installed |
| `--sd` | builds a small CIA and places game data on the SD card |
| `--voice` | adds the Russian voiceover mod (~2 GB of extra downloads) |
| `--jobs 4` | limits CPU usage during compilation |

### Linux

Verified 24.12.2026 on a clean Debian 12 VM with Python 3.11 and the disc image mounted as a CD drive. Full build took ~4 minutes. Game files inside the CIA matched the Windows build and passed emulator verification. `--voice` is untested on Linux.

```bash
sudo apt install python3 python3-venv
sudo dkp-pacman -S 3ds-dev
python3 ports/asterix-xxl/build.py /media/cdrom    # or DISC.iso
```

Install `dkp-pacman` following the [devkitPro guide](https://devkitpro.org/wiki/Getting_Started).

## Installing on the console

1. Copy `xxl.cia` to your SD card.
2. If built with `--sd` or `--voice`, copy the contents of `build/release/sd` to the root of the SD card.
3. Sound requires `sdmc:/3ds/dspfirm.cdc`, dumped by the console itself: Rosalina menu (L + Down + Select) → Miscellaneous options → Dump DSP firmware.
4. Open FBI, select `xxl.cia`, and choose Install CIA. You may delete `xxl.cia` from the SD card afterward.

Saves, mods, button bindings, and `log.txt` live in `sdmc:/3ds/xxl`. Tap the bottom screen to open the menu (mods and "Bottom screen" mode: menu, touch camera, or off). The New 3DS C-Stick controls the camera (configurable in the menu). Press Start + Select to exit.

## Troubleshooting

| Message | Fix |
|---|---|
| Missing `venv` module (Linux) | `sudo apt install python3-venv` |
| devkitPro not found | Install 3DS Development. For custom paths, set `$env:DEVKITPRO = "D:/devkitPro"` |
| Not an ISO image | Save the image as ISO or mount it as a drive |
| No `GameModule.elb` on disc | Different release or wrong disc |
| Untested edition | Build continues, but the result may fail to boot |
| Checksum mismatch | Download corrupted or tampered with. Retry once; do not proceed if it repeats |

## Legal notice

Never distribute `xxl.cia`, `build/`, or `gamedata/`: they contain copyrighted game code and assets. Share only this repository so each user builds from their own disc.

## What the build script runs

| Step | Script |
|---|---|
| Unpack disc without running installer | `tools/iso.py`, `tools/iscab.py` |
| Translate x86 machine code to C | `tools/x86aot/build.py` |
| Generate Windows & Direct3D shims | `common/win32/gen.py` |
| Compile for ARM11 | `tools/x86aot/cc.py`, `common/win32/n3ds.py` |
| Generate icon/banner from disc art, pack CIA | `common/win32/cia.py` |
| Synthesize voiceover mod if requested | `tools/voice.py`, `tools/voice_mod.py` |
