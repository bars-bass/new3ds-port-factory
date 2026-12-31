# All links

Pinned source versions: [tools/manifest.json](../tools/manifest.json). Research notes: [docs/research](research).

## Asterix & Obelix XXL

| Item | Link |
|---|---|
| Co-op mod and game code reverse engineering | https://github.com/Qupci/aoxxl_coop |
| Editor for levels, text, and speech | https://github.com/AdrienTD/XXL-Editor |
| Game memory inspector | https://github.com/AdrienTD/xxl-inspector |
| PC version notes (description only, no licence) | https://github.com/comandeur/d-compilation-asterix-obelix-XXL-PC- |
| Unfair XXL mod, overview | https://aogames.fandom.com/wiki/Unfair_XXL |
| Unfair XXL, video | https://www.youtube.com/watch?v=h9LLiAeft88 |
| Cesar's Challenge mod, overview | https://aogames.fandom.com/wiki/Cesar's_Challenge |
| Cesar's Challenge, video | https://www.youtube.com/watch?v=PHW_2aT6fpQ |
| Beta Rome mod (2025, S.P.Q.R.), release video | https://www.youtube.com/watch?v=xOE2KkBZ3Wg |
| Album *Asterix and the Big Fight*: chieftain duel custom, add-on prologue premise | https://en.wikipedia.org/wiki/Asterix_and_the_Big_Fight |
| Film *The Twelve Tasks of Asterix* | https://en.wikipedia.org/wiki/The_Twelve_Tasks_of_Asterix |
| Roman Turtle Red skin, the only XXL mod on GameBanana | https://gamebanana.com/mods/253523 |
| Speedrun patches and utilities | https://www.speedrun.com/aoxxl/resources |
| AsterixXXL-Advance-Studio editor: GBA only, not applicable here | https://github.com/jonathanfrakesjunior/AsterixXXL-Advance-Studio |
| Early game builds | https://tcrf.net/Prerelease:Asterix_%26_Obelix_XXL_(PlayStation_2,_Windows,_GameCube) |
| Unused content (unread, blocked by anti-bot check) | https://tcrf.net/Asterix_%26_Obelix_XXL_(PlayStation_2,_Windows,_GameCube) |
| Reference: localized edition, Gaul | https://www.youtube.com/watch?v=jY5aQfRSB2c |
| Reference: full 100% playthrough | https://www.youtube.com/watch?v=y-oc3bJcd5Q |

## XXL Russian localization references

| Item | Link |
|---|---|
| New text translation by longyder and Team RIG | https://www.playground.ru/asterix_obelix_xxl/news/dlya_kultovoj_arkady_asterix_obelix_xxl_vyshel_novyj_perevod_v_chest_20_letiya_igry-1671340 |
| Text translation packs | https://www.playground.ru/asterix_obelix_xxl/file/rus |
| Akella edition: Russian text, English voices | https://psxplanet.ru/forum/showthread.php?t=34491 |
| PS2 translation database | https://rgdb.info/games/playstation-2-ps2/asterix-obelix-kick-buttix |
| Dubbing wiki, Alexander Gruzdev (XXL 2, XXL 3) | https://gamerudub.fandom.com/ru/wiki/%D0%90%D0%BB%D0%B5%D0%BA%D1%81%D0%B0%D0%BD%D0%B4%D1%80_%D0%93%D1%80%D1%83%D0%B7%D0%B4%D0%B5%D0%B2 |

## Factory data

| Item | Link |
|---|---|
| Port Radar: catalogue of ports, tools and wishes (public API, no key) | https://app.blikso.com/port-radar/ |
| Game facts: year, machines, genres (CC0) | https://www.wikidata.org/ |
| PC requirements of games | https://store.steampowered.com/ |
| Licence and activity of repositories | https://docs.github.com/en/rest/repos/repos |
| Memory a New 3DS program gets | https://www.3dbrew.org/wiki/Memory_layout |

Sources of the hardware numbers stand in each row of [factory/machines.json](../factory/machines.json); games with free data and where their licence was read, in [factory/open-games.json](../factory/open-games.json).

## Forks and project page

| Item | Link |
|---|---|
| pocketport-anything, Alexispher, MIT, revision `3c76ef9` | https://github.com/Alexispher/pocketport-anything |
| our fork | https://github.com/bars-bass/pocketport-anything |
| PortPipeline, GeneralAtrox, MIT, revision `2055fc9` | https://github.com/GeneralAtrox/PortPipeline |
| our fork | https://github.com/bars-bass/PortPipeline |
| Page font M PLUS Rounded 1c, OFL | https://fonts.google.com/specimen/M+PLUS+Rounded+1c |

## Python tools (installed in `tools/_venv`)

| Package | Version | Licence | Windows wheel SHA-256 |
|---|---|---|---|
| [capstone](https://pypi.org/project/capstone/) | 5.0.9 | BSD (per PyPI) | `732cedbbb56d42e723f14d7af6387f1454194a820b4b96b56d1e53f865ef85d0` |
| [unicorn](https://pypi.org/project/unicorn/) | 2.1.4 | BSD (per PyPI) | `d7107500c64ce5c168fbff6bef9485b5db1350050036f4cea568650cf8bdbdf5` |
| [ziglang](https://pypi.org/project/ziglang/) (C compiler for PC debugging) | 0.17.1 | MIT | `69c3dfc3aff6a297ec4017aa904782c0e450eb988982d7f675d83edce27526fb` |

```bash
python -m venv --system-site-packages tools/_venv
tools/_venv/Scripts/python -m pip install --no-deps -r tools/requirements.txt
```

InstallShield installer format reference: https://github.com/twogood/unshield

## From research reports

The prefix letter indicates the report where the link is analyzed (A, B, C).

### GitHub (115)

- B: [mw3ds](https://github.com/3ds-conspiracy/mw3ds)
- B: [Project_CTR: makerom/ctrtool](https://github.com/3DSGuy/Project_CTR)
- A: [abudndle/psp3ds](https://github.com/abudndle/psp3ds)
- A: [Dolphin3DS](https://github.com/adh64/Dolphin3DS)
- B: [Tombi-Decomp](https://github.com/afsenovilla/Tombi-Decomp)
- B: [custom-robo-recomp](https://github.com/alexander-clawthorne/custom-robo-recomp)
- B: [pocketport-anything](https://github.com/Alexispher/pocketport-anything)
- B: [sh23ds](https://github.com/ankushKun/sh23ds)
- B: [reModel](https://github.com/asdfgasfhsn/reModel)
- B: [CitroWaker](https://github.com/AureoLightz/CitroWaker)
- A: [Azahar](https://github.com/azahar-emu/azahar)
- B: [dcrecomp](https://github.com/Bakkerrrs/dcrecomp)
- B: [bethington/ghidra-mcp](https://github.com/bethington/ghidra-mcp)
- A: [Butterscotch](https://github.com/ButterscotchRunner/Butterscotch)
- B: [saturn-recomp](https://github.com/callumjenkins/saturn-recomp)
- B: [daytona-arcade-recomp-naomi](https://github.com/cdmn1/daytona-arcade-recomp-naomi)
- B: [OpenDSP](https://github.com/Cellenseres/OpenDSP)
- A: [cero37/d2decomped](https://github.com/cero37/d2decomped)
- B: [PSX2CTR](https://github.com/CheeserLPC/PSX2CTR)
- A: [devilAPI/ios3ds](https://github.com/devilAPI/ios3ds)
- B: [libctru](https://github.com/devkitPro/libctru)
- B: [tex3ds](https://github.com/devkitPro/tex3ds)
- A: [E20C1/cinnamon-3ds-toolchain](https://github.com/E20C1/cinnamon-3ds-toolchain)
- A: [efimandreev0/bc2_3ds](https://github.com/efimandreev0/bc2_3ds)
- A: [efimandreev0/NovaGL](https://github.com/efimandreev0/NovaGL)
- A: [efimandreev0/so-loader-3ds](https://github.com/efimandreev0/so-loader-3ds)
- A: [UnityDowngradingTools](https://github.com/efimandreev0/UnityDowngradingTools)
- B: [Aurora](https://github.com/encounter/aurora)
- B: [decomp-toolkit (dtk)](https://github.com/encounter/decomp-toolkit)
- B: [objdiff](https://github.com/encounter/objdiff)
- B: [P3P3DS](https://github.com/endercodezz/P3P3DS)
- B: [DuskLight → Twilight Princess 3D](https://github.com/EstebanPdN/dusklight-3ds)
- B: [mario-kart-64-3ds](https://github.com/EstebanPdN/mario-kart-64-3ds)
- B: [repo](https://github.com/EstebanPdN/worms-3d-decomp)
- B: [worms-3ds](https://github.com/EstebanPdN/worms-3ds)
- B: [splat](https://github.com/ethteck/splat)
- A: [EvilNeboa/godot-3ds](https://github.com/EvilNeboa/godot-3ds)
- B: [DolRecomp](https://github.com/ExpansionPak/DolRecomp)
- A: [exsilium/3ds-d2](https://github.com/exsilium/3ds-d2)
- B: [Star3D](https://github.com/EzequielLuppino/Star3D)
- A: [VirtualPhone](https://github.com/Faefolk333/virtualphone)
- A: [Panama](https://github.com/FantasticDima/Panama)
- B: [fearkov/3dsrecomp](https://github.com/fearkov/3dsrecomp)
- B: [soa-legends-3ds](https://github.com/franadoriv/soa-legends-3ds)
- A: [Franckrst/WinVita](https://github.com/Franckrst/WinVita)
- B: [XenonRecomp](https://github.com/hedge-dev/XenonRecomp)
- B: [sms-3ds](https://github.com/ikevik/sms-3ds)
- B: [GalaxyCTR](https://github.com/Im-Monee/galaxyctr-beta)
- A: [IvaYar/dead-space-3ds-port](https://github.com/IvaYar/dead-space-3ds-port)
- B: [3dstex](https://github.com/JoshBlake/3dstex)
- B: [Nakagawa-Recomp](https://github.com/Jstar269/Nakagawa-Recomp)
- A: [JGL](https://github.com/Lamine10x/JGL)
- A: [NanoJava 3D](https://github.com/littleHatter/NanoJava-3D)
- B: [PuebloCTR](https://github.com/lonelyversemaker/PuebloCTR)
- A: [LÖVE Potion](https://github.com/lovebrew/lovepotion)
- B: [Luma3DS](https://github.com/LumaTeam/Luma3DS)
- B: [kotor-2-3ds](https://github.com/Lyaguf/kotor-2-3ds)
- B: [Mizuchi](https://github.com/macabeus/mizuchi)
- B: [game-decomp-compendium](https://github.com/madpai/game-decomp-compendium)
- A: [DaedalusX64-3DS](https://github.com/masterfeizz/DaedalusX64-3DS)
- B: [m2c](https://github.com/matt-kempster/m2c)
- A: [MonoGame-Homebrew-Toolkit](https://github.com/Memorix101/MonoGame-Homebrew-Toolkit)
- B: [MKW-3DS](https://github.com/MiniBandit/MKW-3DS)
- B: [any3ds](https://github.com/mohammed-hajwani/any3ds)
- B: [gbarecomp](https://github.com/mstan/gbarecomp)
- B: [N64Recomp](https://github.com/N64Recomp/N64Recomp)
- B: [nathsou/3dsrecomp](https://github.com/nathsou/3dsrecomp)
- B: [samourai-64-recomp](https://github.com/nnnns75/samourai-64-recomp)
- A: [Octoblimp/Android-Eclair-3DS](https://github.com/Octoblimp/Android-Eclair-3DS)
- B: [NFSHP2-3DS](https://github.com/Octoblimp/NFSHP2-3DS)
- B: [rt64-3ds](https://github.com/oneup03/rt64-3ds)
- B: [ac-3ds](https://github.com/paaime/ac-3ds)
- B: [albw-native](https://github.com/patrickksmdev/albw-native)
- B: [dream-recomp](https://github.com/phobos665/dream-recomp)
- B: [android-port-devkit](https://github.com/Plastiquewind/android-port-devkit)
- B: [x86-recomp-lifter](https://github.com/Plastiquewind/x86-recomp-lifter)
- B: [WoW3DS](https://github.com/ponuno/WoW3DS)
- A: [Cinnamon](https://github.com/Project-Sunshine-Native/cinnamon-runner)
- B: [XRC](https://github.com/ps4star/XRC)
- B: [WW3ds](https://github.com/raidspokemon7-hue/WW3ds)
- B: [Conker3DSRecomp](https://github.com/Raihwy3/Conker3DSRecomp)
- B: [eyes-of-gold](https://github.com/Raihwy3/eyes-of-gold)
- B: [perfect-engine-launcher](https://github.com/Raihwy3/perfect-engine-launcher)
- B: [PS2Recomp](https://github.com/ran-j/PS2Recomp)
- B: [reG2-3DS](https://github.com/reG2-project/reG2-3DS)
- B: [ReXGlue SDK](https://github.com/rexglue/rexglue-sdk)
- A: [Android2Vita-Candidate-Ports-List](https://github.com/Rinnegatamante/Android2Vita-Candidate-Ports-List)
- A: [lpp-3ds](https://github.com/Rinnegatamante/lpp-3ds)
- B: [Super-Mario-Galaxy-3DS (RobinVRL)](https://github.com/RobinVRL/Super-Mario-Galaxy-3DS)
- B: [ctru-rs](https://github.com/rust3ds/ctru-rs)
- B: [Sims3DS](https://github.com/Ryan3DSMods/Sims3DS)
- A: [saiitanaa/ReSharp3DS](https://github.com/saiitanaa/ReSharp3DS)
- B: [PS2RC](https://github.com/SandstoneDev/PS2RC)
- A: [Scratch Everywhere!](https://github.com/ScratchEverywhere/ScratchEverywhere)
- B: [StarHaven](https://github.com/SecondaryLifer/StarHaven)
- B: [decomp-permuter](https://github.com/simonlindholm/decomp-permuter)
- B: [SaturnRecomp](https://github.com/sonsegajp/SaturnRecomp)
- B: [model3recomp](https://github.com/sp00nznet/model3recomp)
- B: [pcrecomp](https://github.com/sp00nznet/pcrecomp)
- B: [ps3recomp](https://github.com/sp00nznet/ps3recomp)
- B: [psprecomp](https://github.com/sp00nznet/psprecomp)
- B: [xboxrecomp](https://github.com/sp00nznet/xboxrecomp)
- A: [spidychoipro/ruffle-3ds](https://github.com/spidychoipro/ruffle-3ds)
- A: [Terpsichord/ruffle-3ds](https://github.com/Terpsichord/ruffle-3ds)
- A: [gc3ds](https://github.com/Tkibbs14/gc3ds)
- B: [satrecomp](https://github.com/tmcleroy/satrecomp)
- B: [Universal-DB](https://github.com/Universal-Team/db)
- B: [Pokemon HGSS New3DS](https://github.com/unowncollectables/Pokemon-HeartGold-SoulSilver-New3ds)
- B: [SegaRecomp-AutoToolkits](https://github.com/Vorlain/SegaRecomp-AutoToolkits)
- A: [Panda3DS](https://github.com/wheremyfoodat/Panda3DS)
- A: [wokeyfrokey/3DGodotS](https://github.com/wokeyfrokey/3DGodotS)
- B: [psnap-3ds](https://github.com/xXDankeyKongXx/psnap-3ds)
- B: [Cadillacs-Dinosaurs-Old3DS](https://github.com/Yagami-Murakami/Cadillacs-Dinosaurs-Old3DS)
- B: [meshoptimizer](https://github.com/zeux/meshoptimizer)
- A: [moonlight-N3DS](https://github.com/zoeyjodon/moonlight-N3DS)

### Other (8)

- B: [Chris Lewis blog](https://blog.chrislewis.au/snowboard-kids-2-is-100-decompiled/)
- A: [rpy2iiids](https://brian-starfox.itch.io/renpy-to-3ds)
- B: [source](https://gambiconf.substack.com/p/starting-a-decompilation-project)
- B: [cwavtool](https://gamebrew.org/wiki/Cwavtool_3DS)
- B: [GBAtemp thread](https://gbatemp.net/posts/10919700/)
- B: [ixbt.games](https://ixbt.games/en/news/2026/12/22/a-full-fledged-the-witcher-3-in-your-pocket-an-unofficial-android-port-has-been-released-with-mod-and-frame-generation-support.html)
- B: [summary](https://news.lavx.hu/article/ai-agents-decompile-fps-game-using-500-billion-tokens-achieve-83-byte-exact-match)
- B: [PlayPorted 3DS](https://playported.com/runs-on/3ds/)

### 3DS hardware documentation

- A: [GBATEK: 3DS GPU Pitfalls](https://problemkaputt.de/gbatek-3ds-gpu-pitfalls.htm)
- A: [GBATEK: 3DS Video](https://problemkaputt.de/gbatek-3ds-video.htm)
- A: [picasso: shader manual](https://github.com/devkitPro/picasso/blob/master/Manual.md)
- B: [isle-portable: shader outputs must be written once](https://github.com/isledecomp/isle-portable/pull/1035)
- A: [meshoptimizer 0.22 (MIT)](https://github.com/zeux/meshoptimizer), mesh simplification for `tools/mods_slim.py`; stored in `tools/_src/meshoptimizer`, `meshopt.dll` built with zig

### Asterix XXL 2 and Olympic Games: research (27.12.2026)

- A: [1C: Russian edition of XXL 2, Akella, 2008](https://dist.1c.ru/news/novinki_pc_asterix_obelix_xxl_2_missiya_las_vegum_arkada_2888/)
- B: [PCGamingWiki: XXL 2](https://www.pcgamingwiki.com/wiki/Asterix_&_Obelix_XXL_2:_Mission:_Las_Vegum), [Olympic Games](https://www.pcgamingwiki.com/wiki/Asterix_at_the_Olympic_Games): DRM per edition; blocks automated requests
- B: [XXL 2 demo](https://www.gamepressure.com/download/asterix-obelix-xxl-2-mission-las-vegum-demo/z92403), [Olympic Games demo](https://www.gamepressure.com/download/asterix-at-the-olympic-games-demo/z34771): not downloaded
- B: [XXL 2 requirements from readme](https://worthplaying.com/article/2005/9/22/news/27632-asterix-obelix-xxl-2-mission-las-vegum-demo-available-now/)

### AI skills and notes for 3DS porting (27.12.2026)

Read for reference; nothing from them was executed or installed.

- A: [pocketport-anything](https://github.com/Alexispher/pocketport-anything) (MIT): `SKILL.md`, `AGENTS.md`, hardware summary. Per its own author, untested on real hardware
- A: [sh23ds, Silent Hill 2 port](https://github.com/ankushKun/sh23ds): `AGENTS.md`, `port/PERFORMANCE.md`, headless emulator testing
- A: [P3P3DS](https://github.com/endercodezz/P3P3DS), [mw3ds](https://github.com/3ds-conspiracy/mw3ds), [OOT-64](https://github.com/LopezTutoriales/OOT-64-3DS-Port-ESP), [rt64-3ds](https://github.com/oneup03/rt64-3ds), [3D-Skills](https://github.com/oneup03/3D-Skills): lessons incorporated into the `port-3ds` skill; full list in its `sources.md`
- A: [GTA San Andreas port](https://github.com/CheatoOfficial/gta-san-andreas-3ds-port): `AGENTS.md`, rule "GPU buffers must stay alive until the GPU finishes"
- B: [Persona 2, `3DS_OPTIMIZATIONS.md`](https://github.com/chenetulipe/Persona2-Recomp-3ds-port): optimization checklist (in French)

### XXL 2 videos (27.12.2026)

- A: [pl_mpeg](https://github.com/phoboslab/pl_mpeg) (MIT), single-header library in `common/third/pl_mpeg.h`, SHA-256 `3a8cb30c83c2a1147719c30fe0c8b93da2987aa43140077c575b39aaa75fc2c9`
- A: [imageio-ffmpeg 0.8.2](https://pypi.org/project/imageio-ffmpeg/), bundles ffmpeg 9.0.2: reads Bink, writes MPEG-1. Host-only build dependency, not part of the port

### Lossless compression of game data (28.12.2026)

- A: [LZ4 1.10.0](https://github.com/lz4/lz4/tree/v1.10.0/lib) (`lib/` is BSD-2), unpacks GT4 and Burnout 3 data on the console; Python package [lz4](https://pypi.org/project/lz4/) (BSD-3) packs it on the PC
