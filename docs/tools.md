# Tools

Detailed notes: [A — Android, virtual machines, emulators](research/A-android-vm-emu.md), [B — recompilation, decompilation, graphics](research/B-recomp-decomp-gfx.md). Pinned upstream versions: [manifest.json](../tools/manifest.json).

| Source platform | Tooling | Where to read |
|---|---|---|
| Windows game (x86) | 3ds-d2, WinVita, pcrecomp, XRC | B §1 "PC x86", A §5 |
| RenderWare engine | librw + PICA200 backend from REGTA | manifest.json |
| GameCube, Wii | decompilations, PPC recompilers | B §1 "GameCube / Wii" |
| PS2, PSP, Dreamcast | PC recompilers, no 3DS backend | B §1 |
| Xbox | xboxrecomp, Halo3DS example | B §1 "Xbox" |
| N64, PS1 | most mature toolchains | B §1 |
| Android | `.so` loaders only for old armeabi + GLES1 | A §1 |
| GameMaker, LÖVE, Java, ScummVM | ready runtimes | A §2 |
| Models, textures, audio, video | tex3ds, converters, codecs | B §3 |
| Verification | Azahar, `tools/emutest.py` | A §4 |

## The factory

The way of a job from research to release, for any source and any target. How they are used: [port-factory skill](../.claude/skills/port-factory/SKILL.md). Python 3.10 or newer, no packages.

| Script | What it does |
|---|---|
| `tools/factory.py` | the state of a job, its next action, gates with evidence, attempts, permissions; picks a job when none is given |
| `tools/strategy.py GAME --target MACHINE` | compares routes: chance of the whole game and of one place, cheap experiments. Writes nothing |
| `tools/radar.py` | reads [Port Radar](https://app.blikso.com/port-radar/): ports, tools, wishes; `check URL` gives licence and activity of a GitHub repository |
| `tools/chance.py` | one estimate, part by part; `--calibrate` compares estimates with results |
| `tools/target.py` | target packs: `list`, `validate`, `check`, `smoke`, `prove`, `new`, `audit` |
| `tools/gamefacts.py GAME` | year, machines, genres, PC requirements, each with its source |
| `tools/machines.py MACHINE` | the row of a machine and the machines close to it |
| `tools/evidence.py FOLDER` | game files, keys, home folders, mail addresses in a folder that is to be published |
| `tools/webget.py` | part of the others: cache in `build/factory-cache`, time limits, pauses |

| Data | Contents |
|---|---|
| `factory/machines.json` | processor, memory and graphics of each machine, with source; `power_basis` says whether the graphics number was published, reported or estimated |
| `factory/stages.json`, `factory/experiments.json` | stages with their evidence; experiments that can end a route |
| `factory/targets/*.json` | target packs |
| `factory/own-tools.json`, `factory/open-games.json` | what this repository can do itself; games with free code and data |
| `factory/permissions.default.json` | safe defaults; your own copy is `factory/permissions.json`, ignored by git |
| `factory/outcomes.json` | estimates and results of finished jobs |
| `factory/jobs/` | state and evidence of the jobs on this computer, ignored by git |

Exit codes: 0 done, 1 wrong use or damaged state, 2 a gate stays shut, 3 the catalogue is silent, 4 not allowed.

Environment: `PORT_RADAR_API` another address of the catalogue, `FACTORY_CACHE`, `FACTORY_JOBS`, `FACTORY_TARGETS`, `FACTORY_OUTCOMES`, `FACTORY_PERMISSIONS` other places for the files (the tests use them).

## Project scripts

- `tools/build.sh NAME` — build a target. Shared rules live in `tools/port.mk`.
- `tools/emutest.py NAME SCRIPT` — run a script, assertions, and screenshots in an isolated Azahar copy.
- `tools/fetch.py` — fetch upstream sources at pinned versions.
- `tools/iso.py`, `tools/iscab.py` — unpack disc images and InstallShield installers without executing them.
- `ports/asterix-xxl/build.py` — full pipeline from disc image to CIA ([guide](../ports/asterix-xxl/BUILD.md)).
- `common/win32/cia.py` — package a built port into a CIA, either self-contained or with game files on SD (`--sd`).
- `tools/kit.py` — locates devkitPro: `DEVKITPRO` env var, folder next to the workspace, standard install paths. Run by itself it prints the path, or fails when there is none.
- `tools/getbin.py` — downloads makerom, bannertool, and the voice model, verifying SHA-256 checksums.
- `tools/rws2wav.py`, `tools/akella_text.py` — XXL voice lines and Russian localization text.
- `tools/rws.py` — XXL music (stereo) and audio test data. Individual dialogue lines are sliced by `rws2wav.py`.
- `tools/quiet.py` — mutes audio in the test Azahar instance; called by `emutest.py` and `emu.py`.
- `tools/speech_map.py`, `speech_pack.py`, `voice.py`, `voice_mod.py` — XXL Russian voiceover pipeline: subtitle mapping, packing into the game format, voice synthesis, mod packaging.
- `tools/speech_text.py`, `speech_who.py` — verification helpers: what was said in the original and who speaks it.

## CIA tooling versions

| Tool | Source | Licence | Windows archive SHA-256 |
|---|---|---|---|
| makerom 0.19.0 | [Project_CTR](https://github.com/3DSGuy/Project_CTR/releases/tag/makerom-v0.19.0) | MIT | `88df4455e60556374e202d507f54ee03fac7493ec9554ab853157524b6d69db0` |
| bannertool 1.2.3 | [3ds-bannertool](https://github.com/carstene1ns/3ds-bannertool/releases/tag/1.2.3) | MIT | `d0f277bd875e2ad411844378155d27afe124780fcccbd81d9a594e886e2dd3c4` |

On Linux and macOS both tools are built from the same source versions (`tools/getbin.py`, which also lists archive checksums): prebuilt binaries require glibc 2.38. Linux is verified; macOS is untested. Port Title ID: `000400000FB3A100`.

## Voiceover dependencies

Installed into a separate folder `tools/_venv_voice` (1.3 GB, gitignored): `python -m venv tools/_venv_voice`, then `pip install numpy scipy faster-whisper==1.2.1 silero-stress==1.5 torch==2.16.0+cpu --extra-index-url https://download.pytorch.org/whl/cpu`.

| Component | Source | Licence | SHA-256 or version |
|---|---|---|---|
| Silero `v5_cis_base` | [models.silero.ai](https://models.silero.ai/models/tts/ru/v5_cis_base.pt), [docs](https://github.com/snakers4/silero-models) | MIT (`base` only; other models are non-commercial) | `ba41b18f6a707ad93605a162998865e7c087153d2e010a26dd02229dab0e672a` |
| silero-stress (stress marks) | [GitHub](https://github.com/snakers4/silero-stress) | MIT | 1.5 |
| faster-whisper (speech check) | [GitHub](https://github.com/SYSTRAN/faster-whisper) | MIT | 1.2.1, `base` and `base.en` models |

Place the voice model at `build/voice/v5_cis_base.pt`. For generating the voiceover itself, `tools/requirements-voice.txt` is enough — `build.py --voice` installs everything automatically.
