# A. Пути портирования на New 3DS через Android, мобильные платформы, VM/рантаймы и эмуляторы

Срез: 2026-12-24. Только чтение публичных страниц и исходников, ничего не запускалось.

**Обозначения уверенности:** [O] — страницу/репозиторий открывал; [S] — только поисковая выдача; [H] — мой вывод или общие знания, не проверено.
Цифры производительности принадлежат авторам проектов, мной не измерялись. Дата — последний коммит, если не сказано иное.

## 0. Главное

1. **Загрузчик Android `.so` для 3DS существует**, и на нём уже идёт настоящий порт Dead Space Mobile на реальной New 3DS (пока примерно 1 кадр за 5 секунд).
2. **Эмуляторы/трансляторы на самой консоли вышли за пределы «ретро»:** Diablo II (x86, Box86→ARMv6), экспериментальные GameCube-эмуляторы, Android 2.0 и iOS 4.2.1 на голом железе.
3. **У Azahar есть RPC со скриншотом, вводом, сейвстейтами и статистикой производительности** — основа для автономного цикла «собрал → запустил → проверил».

## 1. Android native loaders

| Проект | Что делает | Статус / дата | Ув. |
|---|---|---|---|
| [efimandreev0/so-loader-3ds](https://github.com/efimandreev0/so-loader-3ds) | Динамический линковщик ARMv6 `.so` (переделан из Vita so_util). Только so_util + abi_bridge, без FalsoJNI | 2026-07-14, «сырой» | [O] |
| [efimandreev0/bc2_3ds](https://github.com/efimandreev0/bc2_3ds) | Battlefield: Bad Company 2 (Android **ARMv6** `libbc2.so`) → libctru/NovaGL. Только New 3DS: библиотека занимает >45 МиБ. Звук — заглушка, сети нет | 2026-07-15, релизов не видно; работоспособность в README не подтверждена | [O] |
| [IvaYar/dead-space-3ds-port](https://github.com/IvaYar/dead-space-3ds-port) | Dead Space Mobile: оригинальный ARM32-движок + свой Bionic/JNI слой, GLES 1.x → Citro3D | 2026-11-08, WIP, играбельного релиза нет | [O] |
| [efimandreev0/NovaGL](https://github.com/efimandreev0/NovaGL) | OpenGL ES 1.1 → Citro3D (TEV, свет, FBO, стерео). GLSL не поддерживается | 2026-08-04 | [O] |
| [devilAPI/ios3ds](https://github.com/devilAPI/ios3ds) | Настоящий iOS 4.2.1 нативно на 3DS (не загрузчик игр, а ОС). Заявлены 2D-интерфейс на PICA200, звук, Wi-Fi | 2026-12-21 | [O] |
| [Octoblimp/Android-Eclair-3DS](https://github.com/Octoblimp/Android-Eclair-3DS) | Android 2.0 (Eclair) на голом железе New 3DS XL через linux-3ds | Alpha 1, 2026-10-02 | [O] |
| TheOfficialFloW / Rinnegatamante / v-atamanenko (Vita) | Доноры кода: so_util, FalsoJNI, десятки портов | активны/архивны | [O] |
| Switch `*_nx`, PortMaster | Отдельно не проверял. FalsoJNI-порта под 3DS поиск GitHub не нашёл | — | не проверено |

### Dead Space: ABI, исполняемая память, производительность
- README репозитория говорит «original ARM32 game library», папку APK прямо не называет (по grep). В логах движок получает `GetProcessorArchitecture = armeabi` [O], а Vita-порт той же игры берёт `lib/armeabi/libEAMGameDeadSpace.so` [O]. Вывод: это armeabi [H, уверенность высокая].
- Исполняемая память: в документации репозитория — `svcControlProcessMemory` на Luma3DS (RX), проверка `svcQueryProcessMemory`, сброс D-cache и инвалидация I-cache. Там же заявлено, что **Azahar не реализует `svcControlProcessMemory`** и идёт по ветке `emulator (RX not tested)` [O, утверждение автора].
- HW05: ~75 минут на железе, меню и заставка; геймплей на железе не показан. В Azahar дошли до Chapter I. Скорость на железе ~1 кадр/5 с (неформальное наблюдение автора).
- Память: в HANDOFF — проблемы старта профиля `SystemModeExt 178MB` и переход на 124MB-профиль; требования порта 172 МиБ в проблемном варианте [O].

### armeabi на ARMv6K
- ARMv5TE/ARMv6 + Thumb-1 выполняются; **armeabi-v7a — нет** (Thumb-2, ARMv7) [H]. Значит нужны APK со старой папкой `lib/armeabi`.
- ABI: Android — softfp, devkitARM — hardfp. Решается `__attribute__((pcs("aapcs")))` на каждой импортируемой float-функции (`BC2_SOFTFP` в abi_bridge.h) [O].
- so_util выставляет RWX через `svcControlProcessMemory` [O]. Нужен Luma3DS.
- Риски [H]: armeabi-код считает float программно (медленно; полезно перехватывать libgcc-функции на VFP); возможны вызовы Linux kuser helpers (0xffff0fxx) и различия TLS/pthread. В README so-loader это не описано.

### 3D-игры с plain armeabi (кандидаты)
Источник ABI — README Vita-портов [O]. «GLES1» — по таблице импортов в их исходниках (есть fixed-function, нет `glShaderSource`), это эвристика [H].

| Игра | Библиотека | Графика | Оценка для New 3DS |
|---|---|---|---|
| Dead Space Mobile | armeabi (`libEAMGameDeadSpace.so`) | GLES1 | уже портируется |
| Battlefield: BC2 | ARMv6 `libbc2.so` | GLES1 | лоадер есть |
| Final Fantasy IV: The After Years | `libff4a.so` в armeabi (старые версии) или v7a | GLES1 | хороший кандидат (брать старый APK) |
| ffd-vita (Final Fantasy Dimensions по названию [H]) | armeabi `libjniproxy.so` | GLES1 | кандидат |
| Mass Effect Infiltrator | armeabi `libMassEffect.so` | в импортах есть шейдеры | только если есть GLES1-путь |
| Galaxy on Fire 2 | armeabi `libgof2.so` | в импортах есть шейдеры | то же |
| Anomaly 2, Sleepwalker's Journey | armeabi `libAndroidGame.so` | у Anomaly 2 — трансляция шейдеров | маловероятно |

Vita-порты резервируют 192–320 МБ heap (у Dead Space 250) — это главный барьер, хотя часть там с запасом.
Не подходят: только v7a (Max Payne — `libMaxPayne.so` v7a [S], Modern Combat 3 — v7a [O]), только arm64, Unity, libGDX.
Фильтр кандидатов: [Android2Vita-Candidate-Ports-List](https://github.com/Rinnegatamante/Android2Vita-Candidate-Ports-List): `armeabi` + GLES1 + без fmodex [O].

Обратное направление (не на 3DS, чтобы не путать): Pocket Native, Junepo9/3ds-port-android — 3DS-игры на Android [S/O].

## 2. VM и скриптовые рантаймы

| Технология | Проект | Что есть | Дата | Ув. |
|---|---|---|---|---|
| GameMaker | [Butterscotch](https://github.com/ButterscotchRunner/Butterscotch) | открытый runner байткода GameMaker (VM-сборки; YYC с нативным кодом не подходит), есть 3DS | 2026-12-20 | [O] |
| GameMaker | [Cinnamon](https://github.com/Project-Sunshine-Native/cinnamon-runner) | форк для 3DS/Wii, WAD 8–17; нативные скрипты Undertale, Deltarune гл.1–5. Undertale 30 fps — заявление автора [S] | 2026-12-24 | [O] |
| GameMaker (тулчейн) | [E20C1/cinnamon-3ds-toolchain](https://github.com/E20C1/cinnamon-3ds-toolchain) | препроцессинг ассетов, CIA | — | [O] |
| Godot 4 | [EvilNeboa/godot-3ds](https://github.com/EvilNeboa/godot-3ds) | платформа 3ds, экспорт из редактора, ветки 4.8/4.9-dev; автор предупреждает о сильном участии ИИ. Качество на железе не проверено | 2026-12-20 | [O] |
| Godot 4.3 | [wokeyfrokey/3DGodotS](https://github.com/wokeyfrokey/3DGodotS) | GDScript грузится, **рендерер не работает**, звук заглушён | 2026-12-19 | [O] |
| C#/.NET | [saiitanaa/ReSharp3DS](https://github.com/saiitanaa/ReSharp3DS) (и HadriX69/ReSharp3DS) | nanoCLR; это не Mono — Unity/XNA-игры без переписывания не пойдут [H] | 2026-10-21 | [O] |
| XNA/MonoGame | [MonoGame-Homebrew-Toolkit](https://github.com/Memorix101/MonoGame-Homebrew-Toolkit) | C# → IL2C → C. Платформы PC/Web/DC/Wii/Xbox/PSP/SDL2; **3DS в списке нет**, но это самый реальный кандидат на добавление бэкенда [H] | 2026-12-12 | [O] |
| Unity | официальный экспорт New 3DS в старых версиях | homebrew-пути нет; обсуждения крутятся вокруг неофициальных лицензий/кряков — юридически рискованно. IL2CPP/Mono-порта не найдено | — | [S] |
| Unity (смежное) | [UnityDowngradingTools](https://github.com/efimandreev0/UnityDowngradingTools) | даунгрейд декомпиляций до 2018.2 — **для Vita**, не 3DS | 2026-05-22 | [O] |
| Lua / LÖVE | [LÖVE Potion](https://github.com/lovebrew/lovepotion) | LÖVE на 3DS | 2026-04-26 | [O] |
| Lua | [lpp-3ds](https://github.com/Rinnegatamante/lpp-3ds) | Lua Player Plus | репо живо | [O, только ls-remote] |
| Ren'Py | [rpy2iiids](https://brian-starfox.itch.io/renpy-to-3ds) | конвертер в LÖVE Potion, не сам Ren'Py; in development. Нативного Ren'Py нет | 2026-12 | [O] |
| Scratch | [Scratch Everywhere!](https://github.com/ScratchEverywhere/ScratchEverywhere) | Scratch 3 на C++, WIP | 2026-12-24 | [O] |
| Flash | [spidychoipro/ruffle-3ds](https://github.com/spidychoipro/ruffle-3ds) | Citro3D + софт-фоллбек; нет звука, видео, сейвов | 2026-12-08 | [O] |
| Flash | [Terpsichord/ruffle-3ds](https://github.com/Terpsichord/ruffle-3ds) | ранний форк | 2026-04-20 | [O] |
| J2ME | [Panama](https://github.com/FantasticDima/Panama) (Nano Java), [NanoJava 3D](https://github.com/littleHatter/NanoJava-3D) (M3G/Mascot, экспер.), [JGL](https://github.com/Lamine10x/JGL) (~85% по автору), [VirtualPhone](https://github.com/Faefolk333/virtualphone) (MIDI, Micro3D), RetroArch SquirrelJME | **целый всплеск в ноябре–декабре 2026** | 2026-11/12 | [O] (SquirrelJME — [O] в рецептах) |
| Android Dalvik | только в составе Android-Eclair-3DS | полноценной Java SE/JVM не искал отдельно | — | — |
| JavaScript | поиском не нашёл пригодного игрового рантайма (искал мельком) | — | — | [S] |

**Java-«Ведьмак»:** The Witcher: Crimson Trail (Wiedźmin: Krwawy Szlak, 2007, Breakpoint/Hands-On, 2D-платформер, <0.5 МБ) [S]. Это J2ME, поэтому запускается в Panama/JGL/VirtualPhone без портирования (совместимость конкретного JAR не проверена). Разрешение/версию JAR не нашёл. Это эмуляция 2D-спинофа, а не порт Witcher 1–3.

## 3. Эмуляторы на New 3DS

| Система | Лучший найденный вариант | Замечания | Ув. |
|---|---|---|---|
| N64 | [DaedalusX64-3DS](https://github.com/masterfeizz/DaedalusX64-3DS) | последний релиз 2022-10; развитие стоит. Для отдельных игр лучше нативные рекомпиляции | [O] |
| PS1 | RetroArch `pcsx_rearmed` | есть в рецептах 3DS; свежих замеров не нашёл | [O] |
| GameCube/Wii | [Dolphin3DS](https://github.com/adh64/Dolphin3DS) | настоящий Dolphin с PPC→ARM11 JIT, релизы есть; цифр в README не извлёк. **Обновлён 2026-12-24** | [O] |
| GameCube | [gc3ds](https://github.com/Tkibbs14/gc3ds) | исследовательский; Twilight Princess ~23–37% скорости (замеры автора, окт. 2026) | [O] |
| PSP | [abudndle/psp3ds](https://github.com/abudndle/psp3ds) | не запускает коммерческие игры | [S] |
| Saturn, Dreamcast | **не найдено** (в т.ч. в рецептах libretro 3DS) | тупик | [S/O] |
| DS | TWiLight Menu++ / nds-bootstrap (нативный режим, не эмуляция) | в этот заход не перепроверял | [H] |
| GBA | open_agb_firm (аппаратно), RetroArch mgba/gpsp | open_agb_firm не перепроверял | [H/O] |
| DOS | RetroArch `dosbox_svn` | 3DS-порта с ARM-dynarec не нашёл; Fallout ~9 fps по старому отзыву [S] | [O/S] |
| Win9x | Windows 95 в DOSBox (демонстрация 2016) | непрактично | [S] |
| Amiga / C64 / PC-98 | uae3DS; VICE, np2kai (RetroArch) | | [S/O] |
| Arcade | RetroArch `fbneo`, `mame2000/2003/2003_plus` | | [O] |
| Прочее libretro | `scummvm` в рецептах не увидел — есть отдельная сборка ScummVM для 3DS [H]; `prboom`, `tyrquake`, `ecwolf`, `vitaquake2`, `nxengine` есть | | [O] |
| Стриминг | [moonlight-N3DS](https://github.com/zoeyjodon/moonlight-N3DS) | Sunshine/GameStream, аппаратный декодер на New 3DS; 2026-03-18. «Невозможные» игры работают, но это не порт | [O] |

## 4. Эмуляторы 3DS на ПК для автотестов

- **[Azahar](https://github.com/azahar-emu/azahar)** — стабильная 2127.1.1 (декабрь 2026), есть 2128.0 Alpha 1 [O].
  - Настройки `is_new_3ds`, `cpu_clock_percentage` (5–400), `use_gdbstub`, `enable_rpc_server` (settings.h) [O].
  - RPC в теге 2127.1.1: `ReadMemory, WriteMemory, ProcessList, SetGetProcess, TakeScreenshot, ReadScreenshot, GetPerfStats, SetFreeCam, SaveState, LoadState, SetInput` [O]. Python-клиента по старому пути `dist/scripting/citra.py` нет — написать свой несложно.
  - Есть libretro-ядро (`src/citra_libretro`) → можно гонять из собственного headless-фронтенда [H]. Отдельного headless-режима не проверял.
  - **Ограничения:** тайминг не равен железу (проекты прямо пишут, что замеры Azahar не являются проверкой на железе); не реализован `svcControlProcessMemory` (по Dead Space) — права RX и кэш проверяются только на консоли.
  - exsilium/3ds-d2 и ruffle-3ds используют Azahar как тестовую дорожку; 3ds-d2 дополнительно шлёт отчёты с консоли в Sentry — готовый образец телеметрии с железа [O].
- **[Panda3DS](https://github.com/wheremyfoodat/Panda3DS)** — Lua-скриптинг, ранняя стадия, совместимость ниже; тег v0.9 [O]. New 3DS режим/GDB не проверял.
- Mandarine, Tanuki3DS — не изучал.

## 5. x86 / Windows

| Проект | Что это | Дата | Ув. |
|---|---|---|---|
| [exsilium/3ds-d2](https://github.com/exsilium/3ds-d2) | Немодифицированный `Game.exe` Diablo II LoD 1.14d на New 3DS: ARMv6-порт Box86-dynarec (или AOT), свои WinAPI, горячие функции отрисовки нативные. Проходится: Act II закрыт (v0.5.0) | 2026-11-26 | [O] |
| [Franckrst/WinVita](https://github.com/Franckrst/WinVita) | движок x86(PE32)→ARM для Vita, основа CPU-части 3ds-d2; есть порты StarCraft, Micro Racers на Vita | — | [S] + .gitmodules [O] |
| [cero37/d2decomped](https://github.com/cero37/d2decomped) «Sanctuary Pocket» | не эмуляция, а переписанный движок D2 на New 3DS | 2026-11-17 | [O] |
| Wine-подобный общий слой, winevdm, Box86 «из коробки» для 3DS | **не найдено** | — | [S] |

## 6. Выводы по пригодности для автономной работы (оценка, [H])

- **Высокая автономия:** GameMaker (Cinnamon/Butterscotch), J2ME, LÖVE/Lua, Scratch — запуск и проверка в Azahar через RPC, человек нужен для финальной проверки на железе.
- **Средняя:** Android armeabi + GLES1 (цикл «недостающий импорт → краш → фикс» хорошо автоматизируется, но RX/кэш, память и скорость — только консоль).
- **Низкая:** x86 dynarec, порты с шейдерами, Godot-рендерер, GameCube.
- Для Witcher: реалистичен только J2ME-спиноф (без порта). Этот срез не даёт пути для Witcher 1–3.

## 7. Тупики и что не проверено

- Нет: FalsoJNI для 3DS; Saturn/Dreamcast/играбельный PSP; Unity/IL2CPP/Mono-рантайм; FNA; нативный Ren'Py; Wine-слой.
- Не проверено: Switch `*_nx`, PortMaster, DS/GBA-инструменты, ScummVM и MAME по отдельным релизам, Mandarine, текущее поведение Luma3DS с RWX по release notes, полный список игр с armeabi (нужна проверка самих APK).
- GameTechWiki отдал 403; GameBrew местами устарел.
