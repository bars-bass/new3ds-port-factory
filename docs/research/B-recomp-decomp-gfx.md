# Дерево инструментов: рекомпиляция / декомпиляция / порты / графика → New 3DS

> **Исправлено основной сессией:** утверждение «загрузчиков Android → 3DS не найдено» неверно: есть so-loader-3ds, bc2_3ds и dead-space-3ds-port (см. A-android-vm-emu.md). README kotor-2-3ds открыт отдельно (см. C-main-notes.md). PS2RC собирает под PSP, а 3DS-версия живёт в форках gta-san-andreas-3ds-port и RESA-3DS.

Дата среза: **2026-12-24**. Только чтение публичных страниц; код и бинарники не скачивались и не запускались.

**Как читать метки**
- **[R]** — открыт README/страница (цифры и утверждения принадлежат авторам, на железе мной не проверялись).
- **[S]** — только сниппет поиска / агрегатор.
- **[?]** — не проверял, из общих знаний или из вводной.
- `посл.` — дата последнего коммита по GitHub `commits.atom`.

---

## 0. Главное

1. Вопрос «можно ли» для GameCube/Wii-игр с декомпом уже закрыт практикой: на New 3DS есть порты Twilight Princess, Wind Waker, Sunshine, Galaxy, RE4, Worms 3D, Star Fox-подобной GC-игры (Star3D). Почти все — связка **декомпиляция + свой слой GX→PICA200**.
2. **Переиспользуемой библиотеки GX→PICA200 я не нашёл.** Aurora даёт только D3D12/Vulkan/Metal. Каждый порт пишет свой слой. Это главная дыра в инструментах и главный кандидат на «сделать первым».
3. **Переиспользуемого слоя D3D8/D3D9→citro3d тоже не нашёл** (поиск по запросу ничего не дал).
4. Для N64 готовый стек есть: **N64Recomp + N64ModernRuntime + rt64-3ds**. Для PS1 — **PSX2CTR**.
5. Для PS2 порт NFS HP2 сделан не рекомпиляцией, а переписыванием в C «функция за функцией» моделью Claude Opus 5.5 (по словам автора).
6. Для Dreamcast, PSP, Saturn, Xbox, X360, PS3, Model 2/3 рекомпиляторы есть, но **все под ПК**; 3DS-бэкенда у открытых мной README не видно.
7. Android → 3DS: загрузчики есть (исправлено, см. примечание выше).

---

## 1. Дерево по платформам-источникам

### PS1
| Инструмент | Что делает | Статус / посл. | Увер. |
|---|---|---|---|
| [PSX2CTR](https://github.com/CheeserLPC/PSX2CTR) | Статрекомп MIPS R3000A+GTE → C11, PAL на libctru/citro3d/ndsp, лифтер оверлеев, стерео-3D. Игро-независимый SDK | активен, 2026-12-14. New 3DS; Old 3DS в роадмапе | R |
| [Tombi-Decomp](https://github.com/afsenovilla/Tombi-Decomp) | Matching-декомп + натив-порт (ПК, Android, 3DS) | 2026-12-24 | R |
| ePSX-подобные эмуляторы на 3DS | не исследовалось | — | ? |

### N64 (самая зрелая ветка)
| Инструмент | Что делает | Посл. | Увер. |
|---|---|---|---|
| [N64Recomp](https://github.com/N64Recomp/N64Recomp) | MIPS → C | 2026-11-03 | R |
| [rt64-3ds](https://github.com/oneup03/rt64-3ds) | Рендерер F3DEX/F3DEX2 на citro3d + платформенный слой под N64ModernRuntime, стерео, интерполяция 60, гайд `docs/porting-a-game.md`, хост-тесты, автопрогон в Azahar. MIT. Есть игры DK64, Banjo-Kazooie, Goemon 64 (автор: на New 3DS полная скорость) | 2026-12-24 | R |
| [OpenDSP](https://github.com/Cellenseres/OpenDSP) | Открытая DSP-прошивка (BSD-2), встроена в rt64-3ds | 2026-12-23 | R |
| Декомпы: oot, papermario, mk64, F-Zero X, GoldenEye, Perfect Dark | исходники для прямых портов | — | S/R |

### GameCube / Wii
| Инструмент | Что делает | Посл. | Увер. |
|---|---|---|---|
| [decomp-toolkit (dtk)](https://github.com/encounter/decomp-toolkit) | анализ/сплит DOL/REL, извлечение дисков, сборка matching-проектов (+ dtk-template) | 2026-11-15 | R |
| [objdiff](https://github.com/encounter/objdiff) | сравнение объектников | 2026-10-19 | R (жив) |
| [Aurora](https://github.com/encounter/aurora) | source-level слой GX/PAD/DVD/CARD на SDL3 (Win/Linux/macOS/iOS/Android). **PICA-бэкенда нет** | 2026-11-05 | R |
| [DolRecomp](https://github.com/ExpansionPak/DolRecomp) | статрекомп PowerPC GC/Wii (C и LLVM бэкенды), ранняя поддержка Wii U; графика/аудио — на хосте | 2026-10-10 | R |
| [Super-Mario-Galaxy-3DS (RobinVRL)](https://github.com/RobinVRL/Super-Mario-Galaxy-3DS) | DolRecomp + свой слой Wii на 3DS, софтверный GX. Автор: не играбельно; в основном Codex | — | R |
| [gc3ds](https://github.com/Tkibbs14/gc3ds) | **не рекомп, а эмулятор GC на New 3DS** (JIT + PICA). Автор: TP ≈34% скорости в Ордоне, ≈23.5% в тяжёлой зоне; «не пригодный эмулятор» | 2026-12-19 | R |
| GX→PICA слои внутри портов | [sms-3ds](https://github.com/ikevik/sms-3ds) (`gx/`, TEV-компилятор), [Star3D](https://github.com/EzequielLuppino/Star3D) («Stellaris engine»), [ac-3ds](https://github.com/paaime/ac-3ds), [soa-legends-3ds](https://github.com/franadoriv/soa-legends-3ds), [custom-robo-recomp](https://github.com/alexander-clawthorne/custom-robo-recomp) (`runtime/gx.c`), CitroWaker | — | R(sms, Star3D) / S |

### PS2
| Инструмент | Что делает | Посл. | Увер. |
|---|---|---|---|
| [PS2Recomp](https://github.com/ran-j/PS2Recomp) | R5900 → C++ (MMI, VU0 macro), рантайм, IOP. «Experimental» | 2026-12-22 | R |
| [PS2RC](https://github.com/SandstoneDev/PS2RC) | конвертер PS2 → **PSP** (не 3DS), заточен под GTA SA PAL; нужен PSP с 64 МБ; автор: транслированный код ~13 МБ + RAM PS2 ~28 МБ. Source-available | 2026-10-27 | R |
| [NFSHP2-3DS](https://github.com/Octoblimp/NFSHP2-3DS) | не инструмент, но пример «PS2 → 3DS» | 2026-12-24 | R |

PS2→3DS универсального инструмента не найдено. PS2RC (PS2 на 64-МБ PSP) — сильный прецедент.

### PSP
- [Nakagawa-Recomp](https://github.com/Jstar269/Nakagawa-Recomp) — PSP → **только Windows x64**, GPL-3.0. Посл. 2026-12-24. [R]
- [psprecomp](https://github.com/sp00nznet/psprecomp) — тулкит Allegrex → C. Посл. 2026-11-21. [R]
- [P3P3DS](https://github.com/endercodezz/P3P3DS) — Persona 3 Portable на 3DS, «recomp», beta по PlayPorted. [S]

### Dreamcast / Naomi
- [dream-recomp](https://github.com/phobos665/dream-recomp) — SH-4 → C++, вывод macOS/Win/Linux, Vulkan; покрытие кода 79–90% (по автору), без dev-интерпретатора ни один тайтл пока не собирается. Посл. 2026-10-29. [R]
- [dcrecomp](https://github.com/Bakkerrrs/dcrecomp) — SH-4 → C, DC/Naomi. [S]
- 3DS-бэкенда не найдено.

### Saturn
Все под ПК, зрелость спорная [S]: [SaturnRecomp](https://github.com/sonsegajp/SaturnRecomp) (по описанию — пока интерпретатор, AOT неполный), [saturn-recomp](https://github.com/callumjenkins/saturn-recomp), [satrecomp](https://github.com/tmcleroy/satrecomp), [SegaRecomp-AutoToolkits](https://github.com/Vorlain/SegaRecomp-AutoToolkits).

### Xbox / Xbox 360 / PS3
- [xboxrecomp](https://github.com/sp00nznet/xboxrecomp) — x86 XBE → C, D3D8/NV2A; хосты Win/Linux/macOS. v0.19.0, 2026-12-07. [R]
- [XenonRecomp](https://github.com/hedge-dev/XenonRecomp) — X360 → C++, **рантайма нет**; посл. 2025-08-04 (тихо). [R]
- [ReXGlue SDK](https://github.com/rexglue/rexglue-sdk) — X360 → C++, ранняя разработка; 2026-12-13. [R]
- [ps3recomp](https://github.com/sp00nznet/ps3recomp) — PS3; 2026-11-22. [R]
- Для New 3DS (256 МБ, ARM11) X360/PS3 считаю тупиком: у PS3 одной XDR-памяти 256 МБ.

### DS / 3DS / GBA / старые консоли
- [gbarecomp](https://github.com/mstan/gbarecomp) — GBA ARM/Thumb → C++ (beta), 3DS не упомянут. 2026-12-22. [R]
- GBA-декомпы как источник: [zelda-tmc-3ds, emerald-3ds — см. PlayPorted], Metroid Zero Mission 3DS, Super Metroid 3DS (snesrev) — [S].
- DS: [Pokemon HGSS New3DS](https://github.com/unowncollectables/Pokemon-HeartGold-SoulSilver-New3ds) — автор: overworld ~60 fps на New 3DS. [R] Самостоятельно статус `ndsrecomp` не проверен [?].
- 3DS как источник (3DS → ПК/мобайл): [fearkov/3dsrecomp](https://github.com/fearkov/3dsrecomp) (2026-11-24), [nathsou/3dsrecomp](https://github.com/nathsou/3dsrecomp) (2026-11-15), [any3ds](https://github.com/mohammed-hajwani/any3ds) (iOS), [albw-native](https://github.com/patrickksmdev/albw-native). Для нашей цели не нужны. [S]

### PC x86 (DX7/8/9)
| Инструмент | Что делает | Посл. | Увер. |
|---|---|---|---|
| [XRC](https://github.com/ps4star/XRC) | x86-32 (PE/ELF/Mach-O/raw) → C; пример FFXIII: 55 770 функций, игра проходится целиком (ПК/Android). Язык Odin | 2026-12-18 | R |
| [x86-recomp-lifter](https://github.com/Plastiquewind/x86-recomp-lifter) (на [pcrecomp](https://github.com/sp00nznet/pcrecomp)) | x86 PE → C, оптимизации под ARM64 | 2026-12-20 / pcrecomp 12-23 | R |
| [android-port-devkit](https://github.com/Plastiquewind/android-port-devkit) | плагин Claude Code + Win32/D3D9 хост (DXVK+Turnip) для Android ARM64 | 2026-12-24 | R |
| Свои движки | [sh23ds](https://github.com/ankushKun/sh23ds) (новый движок на C, New и Old 3DS), [mw3ds](https://github.com/3ds-conspiracy/mw3ds) (движок Morrowind с нуля, сборки New/Old), [Sims3DS](https://github.com/Ryan3DSMods/Sims3DS), [WoW3DS](https://github.com/ponuno/WoW3DS) (режим 178 МБ), [reG2-3DS](https://github.com/reG2-project/reG2-3DS) | 2026-11/12 | R |

XRC и x86-lifter рассчитаны на 64-битные хосты; бэкенда ARM11/PICA нет. Для 3DS это доработка рантайма.

### Аркады
- [model3recomp](https://github.com/sp00nznet/model3recomp) — PPC603e, alpha, 2026-10-10. [R]
- [reModel](https://github.com/asdfgasfhsn/reModel) — Model 2, натив + WASM. [R]
- [daytona-arcade-recomp-naomi](https://github.com/cdmn1/daytona-arcade-recomp-naomi) [S].
- На 3DS: [samourai-64-recomp](https://github.com/nnnns75/samourai-64-recomp) (Samurai Shodown 64), [Cadillacs-Dinosaurs-Old3DS](https://github.com/Yagami-Murakami/Cadillacs-Dinosaurs-Old3DS) [S].

### Android (как источник и как цель)
- **Источник → 3DS:** so-loader-3ds, bc2_3ds, dead-space-3ds-port (исправлено).
- Моё умозаключение (не проверено ни одним проектом): старые Android-игры с `armeabi` (ARMv5TE) `.so` — это код, который ARM11 в принципе исполняет без трансляции. Нужны загрузчик ELF, заглушки JNI/bionic и GLES1 через NovaGL/picaGL. `armeabi-v7a` (ARMv7/NEON) не подойдёт.
- **Android как цель:** XRC, android-port-devkit, Aurora.
- PocketPort (ниже) умеет ARM64 → C99.

### Универсальные 3DS-тулкиты
- [pocketport-anything](https://github.com/Alexispher/pocketport-anything) — ARM64/x86-64/MIPS32 → C99, Citro3D, meshoptimizer LOD. Сам автор: «не конвертер в один клик», на физической 3DS не проверено (`UNVERIFIED_ON_HW`), readiness 72%. 2026-12-19. [R]

---

## 2. Декомпиляция и ИИ

### Инструменты
| Инструмент | Назначение | Посл. | Увер. |
|---|---|---|---|
| [m2c](https://github.com/matt-kempster/m2c) (наследник mips2c) | asm → черновой C | 2026-10-22 | R (жив) |
| [splat](https://github.com/ethteck/splat) | сплит ROM (N64/PS1/PSP) | 2026-12-01 | R (жив) |
| [objdiff](https://github.com/encounter/objdiff), asm-differ, [decomp-permuter](https://github.com/simonlindholm/decomp-permuter) | diff и перебор перестановок | 10-19 / — / 11-10 | R/? |
| decomp.me | онлайн-scratch | — | ? |
| [Mizuchi](https://github.com/macabeus/mizuchi) | конвейер matching: m2c + Claude + компиляция-проверка с ретраями | 2026-08-17 | R |
| [game-decomp-compendium](https://github.com/madpai/game-decomp-compendium) | «память для ИИ-агентов»: ~790 проектов, тупики, 8 скиллов | 2026-10-08 | R |
| GhidraMCP (LaurieWired), [bethington/ghidra-mcp](https://github.com/bethington/ghidra-mcp) (200+ инструментов, headless), ida-pro-mcp (нужна платная IDA), официальный MCP Hex-Rays (IDA 9.5), re-mcp (IDA+Ghidra), REA | агент ↔ дизассемблер | 2026 | S |

### Опубликованные результаты
- **Snowboard Kids 2 — 100%** matching, 17.05.2026, [блог Chris Lewis](https://blog.chrislewis.au/snowboard-kids-2-is-100-decompiled/) [R]: Claude, GLM, Codex; проект шёл с сентября 2024; на последних 10 функциях лучшим был Codex 5.5 xhigh; помогали люди из N64-сообщества. Это **не** автономный прогон.
- Klonoa (GBA), Claude Code: 51% из 663 функций к августу ([источник](https://gambiconf.substack.com/p/starting-a-decompilation-project)) [S].
- FPS-игра, 16 агентов, ~600–700 млрд токенов: 99% функций «есть», 83% байт-в-байт ([пересказ](https://news.lavx.hu/article/ai-agents-decompile-fps-game-using-500-billion-tokens-achieve-83-byte-exact-match)) [S]. Наличие функции ≠ корректная работа.
- Worms 3D: 17 214 функций, 85.65% байт инструкций, Codex + Claude Code ([репо](https://github.com/EstebanPdN/worms-3d-decomp)) [R].
- Единой метрики «success rate агента» не нашёл: все цифры — проектные.

---

## 3. Графика, ассеты, звук, видео

```
GL/GX/DX → PICA200
├─ citro3d (devkitPro) — база; посл. 2023-10-28 (стабилен) [R]
├─ picasso — ассемблер вершинных/геометрических шейдеров [R жив]
├─ GL-обёртки
│   ├─ NovaGL — GLES 1.1 → citro3d, TEV-компилятор GL_COMBINE; GLSL нет; 2026-08-04 [R]
│   ├─ picaGL — OpenGL → PICA; посл. 2020-07-14 (заброшен) [R]
│   └─ c3dgl — не подтверждён (по угаданному адресу README нет) [?]
├─ N64 display lists → rt64-3ds [R]
├─ GX → только встроенные слои портов (раздел 1) 
├─ D3D8/9 → ничего не найдено
└─ GLES2/GLSL → PICA, общий конвертер шейдер→TEV: не найден
   (MojoShader не проверял [?]; mesa-бэкенда для PICA не видел, отдельно не искал [?])
```
**Принцип** (факт железа): фрагментных шейдеров нет, есть 6 TEV-комбайнеров; у GC — 16 стадий (таблица в GalaxyCTR DETAILS.md [R]). Шейдер нельзя «перевести», его переписывают вручную: комбайнеры, многопроход, запекание.

| Задача | Инструмент | Увер. |
|---|---|---|
| Текстуры ETC1/ETC1A4 | [tex3ds](https://github.com/devkitPro/tex3ds) (2024-10-13), [3dstex](https://github.com/JoshBlake/3dstex) | R/S |
| Упрощение мешей | [meshoptimizer](https://github.com/zeux/meshoptimizer) (2026-12-13) | R |
| Аудио | DSP-ADPCM через DSPADPCM; [cwavtool](https://gamebrew.org/wiki/Cwavtool_3DS); OpenDSP | S/R |
| Видео | **mobipeg** — открытый форк FFmpeg с кодированием MobiClip ([тема GBAtemp](https://gbatemp.net/posts/10919700/)); H.264 через аппаратный MVD (так делает PuebloCTR, только New 3DS) | S/R |

---

## 4. Тулчейны и отладка
| | | Увер. |
|---|---|---|
| devkitARM + [libctru](https://github.com/devkitPro/libctru) (2026-12-21) | основной путь | R |
| [ctru-rs](https://github.com/rust3ds/ctru-rs) (2026-12-05) | Rust | R |
| Zig | не проверял | ? |
| 3dstool/3dstools (2023-11), [Project_CTR: makerom/ctrtool](https://github.com/3DSGuy/Project_CTR) (2026-10-11), bannertool (репо Steveice10 не отдаёт README — искать зеркало) | упаковка CIA | R |
| [Luma3DS](https://github.com/LumaTeam/Luma3DS) (2026-12-06) — GDB stub; 3dslink — заливка по Wi-Fi | железо | R/? |
| Azahar (эмулятор) — используется для автопрогонов (`azahar-run.sh` в rt64-3ds); **fps в нём не равен консольному** (CitroWaker это прямо пишет) | R |
| Эмуляторы-эталоны источника: Dolphin, PCSX2, DuckStation, PPSSPP, Flycast, xemu, Xenia, RPCS3, Supermodel | ? |

Списки портов: [PlayPorted 3DS](https://playported.com/runs-on/3ds/) (≈40 нативных портов) [R], [Universal-DB](https://github.com/Universal-Team/db) (2026-12-24) [R], GBAtemp, GameBrew, r/3dshacks; awesome-3ds не проверял.

---

## 5. Порты New 3DS 2025–2026

### Те, что у вас уже есть
FPS — заявления авторов.

| Порт / репо | Техника | FPS | Память | ИИ (по автору) |
|---|---|---|---|---|
| [GalaxyCTR](https://github.com/Im-Monee/galaxyctr-beta) v0.25.0 (12-18) | декомп Petari + свой GX→PICA | цель 30, тяжёлые зоны ниже | режим 96 МБ не влезает: ~13 МБ сверх | код порта пишет Claude Code |
| [DuskLight → Twilight Princess 3D](https://github.com/EstebanPdN/dusklight-3ds) | Dusklight + zeldaret/tp, свой рендерер | 30 (таблица v1.0; бейдж «v1.0 coming soon», beta 03: 28 / мин. 17.9) | 124 МБ: программа ~20, heap 75 МиБ, linear 29 МиБ | Codex + Claude Code |
| [CitroWaker](https://github.com/AureoLightz/CitroWaker) 1.0.2 / 1.0.3b1 | SwitchWaker + Aurora, GX→PICA; игра, декодер и рендер на разных ядрах | море 18–21, Башня Богов 20–28 | не указано | «solid chunk» Codex и Claude Code |
| альтернативный [WW3ds](https://github.com/raidspokemon7-hue/WW3ds) v1.4 | натив-порт | 15–25, местами <10 | не указано | есть AGENTS.md |
| [PuebloCTR](https://github.com/lonelyversemaker/PuebloCTR) | CubeEvil4 (декомп RE4), citro3d, DSP, MVD H.264 | ~25–30 | не указано | в README не заявлено |
| [NFSHP2-3DS](https://github.com/Octoblimp/NFSHP2-3DS) v1.0.5 | переписан в C из PS2-бинарника, сверка с диском | не нашёл | режим 178 МБ | Claude Opus 5.5 «декомпилировал целиком и портировал», автор тестировал на железе |
| [sms-3ds](https://github.com/ikevik/sms-3ds) 0.1.3b | декомп + PC-порт (chasem-dev), GX→PICA, JAudio на отдельном ядре, ETC1 | 30 / 29 / 25, мин. ~24 | ~124 МБ (по PORTING.md, бюджет приложения) | Claude Code, коммиты co-authored |
| [worms-3ds](https://github.com/EstebanPdN/worms-3ds) beta-02 | свой декомп GC PAL → натив | ~20–25 (страница автора, [S]) | не указано | Codex + Claude Code |
| [StarHaven](https://github.com/SecondaryLifer/StarHaven) 1.3.x | декомп pmret/papermario | 60 с интерполяцией (New), ~30 (Old) | 124 МБ; universal CIA 64 МБ на Old | не нашёл |

### Ещё заметные
| Порт | Техника | Заметки |
|---|---|---|
| [Star3D](https://github.com/EzequielLuppino/Star3D) (12-22) | foxhollow + SFA-Decomp, «Stellaris engine» | GC-игра 2002 г. |
| [MKW-3DS](https://github.com/MiniBandit/MKW-3DS) (12-20) | rebuild | New: цель 60, зависит от трассы |
| [Conker3DSRecomp](https://github.com/Raihwy3/Conker3DSRecomp) (12-17) | CBFD-Recompiled + rt64-3ds | 30/60 интерп., wireless на 4 |
| [eyes-of-gold](https://github.com/Raihwy3/eyes-of-gold) (12-22) | GoldenEye декомп+PC-порт | ИИ для 3DS-слоя |
| [perfect-engine-launcher](https://github.com/Raihwy3/perfect-engine-launcher) (11-19) | декомп Perfect Dark | только New; пройдена 1-я миссия |
| [sh23ds](https://github.com/ankushKun/sh23ds) (12-19) | новый движок на C под PC-ассеты | **и Old 3DS** |
| [mw3ds](https://github.com/3ds-conspiracy/mw3ds) (12-14) | движок Morrowind с нуля | New и Old |
| [kotor-2-3ds](https://github.com/Lyaguf/kotor-2-3ds) (12-24) | rebuild, alpha | README не открылся [S] |
| [Sims3DS](https://github.com/Ryan3DSMods/Sims3DS), [WoW3DS](https://github.com/ponuno/WoW3DS), [reG2-3DS](https://github.com/reG2-project/reG2-3DS) | rebuild / декомп | WoW: 178 МБ |
| [mario-kart-64-3ds](https://github.com/EstebanPdN/mario-kart-64-3ds), [psnap-3ds](https://github.com/xXDankeyKongXx/psnap-3ds) | декомп / N64Recomp со своим рендером | |

---

## 6. Ведьмак
- Порта The Witcher 1/2/3 на 3DS или Vita **не найдено** [S].
- xoreos (реимплементация движков BioWare Aurora): Ведьмак в целях проекта, но играбельного handheld-билда не найдено.
- 22.12.2026 новость о неофициальном Android-порте Witcher 3 ([ixbt.games](https://ixbt.games/en/news/2026/12/22/a-full-fledged-the-witcher-3-in-your-pocket-an-unofficial-android-port-has-been-released-with-mod-and-frame-generation-support.html)) — не открывал, к 3DS не относится.
- Декомпа Ведьмака 2 не искал отдельно.

## 7. Категории автономности (моя оценка, не факты из источников)
| Кат. | Условие | Участие человека |
|---|---|---|
| A | есть декомп/исходники **и** ПК-порт на GL/GX + готовый соседний 3DS-слой | агент почти сам; человек — запуск на железе, оценка картинки/звука |
| B | N64/PS1 с готовым стеком (rt64-3ds, PSX2CTR) | агент сам до загрузки; человек — поиск сбоев по игре на железе |
| C | GC/Wii с декомпом, но без слоя под эту игру | долгая автономная работа; человек регулярно тестирует |
| D | только бинарник (PS2, PC) | реально (NFS HP2), но объём и верификация велики |
| E | PS3/X360, шейдерные PC-игры DX9+ | только «перестройка игры заново» на своих ассетах-демейках |

Узкое место везде одно: **проверка на реальной консоли**. Без человека доступен только Azahar, а он не показывает настоящую скорость.

## 8. Что не проверено
ndsrecomp, AntiStatic toolkit, MojoShader, c3dgl, asm-differ, decomp.me, Zig, 3dslink, профилирование citro3d, awesome-3ds, память CitroWaker/PuebloCTR/Worms.
