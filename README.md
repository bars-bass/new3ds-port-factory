# New 3DS Port Factory

Unofficial fan ports of **Asterix & Obelix XXL**, **Asterix & Obelix XXL 2**, **Asterix at the Olympic Games**, **Gran Turismo 4** and **Burnout 3: Takedown** for the New Nintendo 3DS.

**[Project page with port cards](https://bars-bass.github.io/new3ds-port-factory/)** · [Asterix 3DS ports](https://bars-bass.github.io/new3ds-port-factory/games/asterix-3ds-ports.html) · [Gran Turismo 4 on 3DS](https://bars-bass.github.io/new3ds-port-factory/games/gran-turismo-4-3ds.html) · [Burnout 3 on 3DS](https://bars-bass.github.io/new3ds-port-factory/games/burnout-3-takedown-3ds.html)

**An experiment: can AI agents port games to the New Nintendo 3DS on their own?**
This is an attempt at an "AI factory" for autonomous ports, not a finished product. Things break, and most results are checked in an emulator first.

**Already ported:** Asterix & Obelix XXL, Asterix & Obelix XXL 2, Asterix at the Olympic Games. **In progress:** Gran Turismo 4 and Burnout 3: Takedown. Details for each port are in [the table](#ports).

New ports and improvements are very welcome: open a pull request. See [CONTRIBUTING.md](CONTRIBUTING.md).

> **No game files here.** No CIA, ROM, disc image, level, sound or code translated from a game. You need your own legal copy of every game, and copy protection is not bypassed.

## How it works

1. The agent reads the [port-3ds](.claude/skills/port-3ds/SKILL.md) skill: workflow, hardware limits, and the list of past problems.
2. The [translator](tools/x86aot/README.md) turns Windows x86 machine code into C for the console's CPU. This runs on your own machine from your own copy.
3. The [compatibility layer](common/win32/README.md) replaces Windows, Direct3D 9, and DirectSound.
4. The [robot](tools/robot.py) plays through the game in a headless emulator with sound off and looks for crashes.
5. A human verifies the result on a real console.

## Ports

Cards with screenshots, status, and build guides are on the [project page](https://bars-bass.github.io/new3ds-port-factory/). It is generated from [docs/landing/ports.json](docs/landing/ports.json).

**Already ported**

| Port | Status as of 28.12.2026 |
|---|---|
| [Asterix & Obelix XXL](ports/asterix-xxl/README.md) | Runs on New 3DS; the robot finished all six levels in the emulator |
| [Asterix & Obelix XXL 2](ports/asterix-xxl2/README.md) | Full game (PC demo program + data from your PS2 disc) runs in the emulator; not played to the end, not tested on console |
| [Asterix at the Olympic Games](ports/asterix-olympic/README.md) | Full game (PC demo program + levels from your disc) runs in the emulator; not played to the end, not tested on console |

**In progress**

| Game | Status |
|---|---|
| [Gran Turismo 4](ports/gt4/README.md) | Quick race is playable in the emulator: 95 tracks, 722 cars, up to 5 rivals; never run on console yet |
| [Burnout 3: Takedown](ports/burnout3/README.md) | Races, crashes, and the first career events are playable in the emulator; never run on console yet. Only the 3DS layer is published here: the upstream game code has no open-source licence |

**Planned:** The Witcher (2007, Windows). Work has not started; research comes first.

## Repository layout

| Folder | Contents |
|---|---|
| [.claude/skills/port-3ds](.claude/skills/port-3ds/SKILL.md) | AI agent skill: accumulated porting experience |
| [tools](docs/tools.md) | Build scripts, emulator autotests, format parsers |
| [tools/x86aot](tools/x86aot/README.md) | x86-to-C static translator |
| [common/win32](common/win32/README.md) | Windows, Direct3D 9, and DirectSound replacement layer |
| [common/platform-test](common/platform-test/tests/README.md) | Screen, menu, and controls test app |
| [common/level-view](common/level-view/README.md) | Static XXL level viewer without game logic |
| [ports](ports) | Individual game ports |
| [docs/research](docs/research) | Technical research notes |
| [docs/landing](docs/landing) | Project landing page: card data, template, builder |
| [third_party](third_party) | Forks of external tools attached as git submodules |

```bash
python tools/fetch.py asterix-xxl          # tool sources at pinned versions
bash tools/build.sh platform-test          # build .3dsx (requires devkitPro)
python tools/emutest.py platform-test      # test in a separate Azahar copy
```

Porting XXL from your own disc: [build guide](ports/asterix-xxl/BUILD.md).

## Forks of external tools

The three Asterix games, Gran Turismo 4, and Burnout 3 were ported **without** these two projects. Later we studied similar repositories, found these two, and forked them as permitted by their MIT licence. They are connected for upcoming ports.

| Project | Author | Licence | What it provides | Our fork |
|---|---|---|---|---|
| [pocketport-anything](https://github.com/Alexispher/pocketport-anything) | [Alexispher](https://github.com/Alexispher) (Hcvll in licence) | MIT | AI-assisted 3DS porting toolkit: ARM64, x86-64, and MIPS32 to C, hardware rules, Azahar checks | [bars-bass/pocketport-anything](https://github.com/bars-bass/pocketport-anything) |
| [PortPipeline](https://github.com/GeneralAtrox/PortPipeline) | [GeneralAtrox](https://github.com/GeneralAtrox) | MIT | Translates Dreamcast, Saturn, GameCube, Xbox, Xbox 360, N64, Mega Drive, and GBA code to C one function at a time and checks each against the original in an emulator | [bars-bass/PortPipeline](https://github.com/bars-bass/PortPipeline) |

We had read the checklists from [pocketport-anything](https://github.com/Alexispher/pocketport-anything) earlier: [risks.md](.claude/skills/port-3ds/risks.md) was compiled from them. None of its code was used in the ports.

```bash
git submodule update --init --depth 1      # fetch both forks into third_party
```

## Other public repositories

This project builds on open-source work by others. Apart from the parts listed in [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md), their code is not copied here: [tools/fetch.py](tools/fetch.py) downloads what is needed from the authors' sites, and versions and licences are recorded in [tools/manifest.json](tools/manifest.json).

| Purpose | Repositories |
|---|---|
| Foundation | [libctru](https://github.com/devkitPro/libctru), [Azahar](https://github.com/azahar-emu/azahar), [Luma3DS](https://github.com/LumaTeam/Luma3DS), [Project_CTR](https://github.com/3DSGuy/Project_CTR) |
| Windows code translation | [3ds-d2](https://github.com/exsilium/3ds-d2), [WinVita](https://github.com/Franckrst/WinVita) |
| XXL engine reverse engineering | [aoxxl_coop](https://github.com/Qupci/aoxxl_coop), [XXL-Editor](https://github.com/AdrienTD/XXL-Editor), [xxl-inspector](https://github.com/AdrienTD/xxl-inspector) |
| AI agent guidelines | [sh23ds](https://github.com/ankushKun/sh23ds), [3D-Skills](https://github.com/oneup03/3D-Skills) |
| Other 3DS ports | [PuebloCTR](https://github.com/lonelyversemaker/PuebloCTR), [mario-kart-64-3ds](https://github.com/EstebanPdN/mario-kart-64-3ds), [kotor-2-3ds](https://github.com/Lyaguf/kotor-2-3ds), [NFSHP2-3DS](https://github.com/Octoblimp/NFSHP2-3DS) |

Full list: [docs/links.md](docs/links.md).

## Legal

Our own code is under the [MIT licence](LICENSE). Third-party parts and what the licence does not cover are listed in [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md).

XXL engine addresses and struct fields come from xxl-inspector (Adrian Geuss) and aoxxl_coop (Qupci); the level file format is documented in XXL-Editor (AdrienTD); all three projects are under the MIT licence. InstallShield installer archives are unpacked following [unshield](https://github.com/twogood/unshield) (MIT).

Unofficial fan project. Not affiliated with Nintendo, Asterix rights holders, or the publishers and developers of any of these games. Names, trademarks, and in-game imagery belong to their respective owners.
