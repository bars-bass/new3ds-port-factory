# Заметки основной сессии (открытые страницы, если не сказано иное)

- Память New 3DS: APPMEMTYPE 6 = 124 МБ, 7 = 178 МБ (3dbrew Memory_layout).
- Halo3DS (Generalkidd/Halo3DS, база OpenCE): Xbox 64 МБ -> 3DS. Кампания, 20-30 fps на New 3DS со слов автора (FRVR); README: Old и New. Опровергает «Xbox = гипотеза» в артефакте.
- MaxPayn3DS (regularfoot): Max Payne с Xbox-данных, Old/New 3DS.
- DarkSouls3DS (bukovinianforest): конвертер DSR + новый runtime, PoC; последняя версия «not tested on a console yet».
- WoW3DS (ponuno): клиент WoW 1.12.1, CIA 178 МБ и 124 МБ, конвертер на ПК.
- NFSUG-3DS (Octoblimp): Speed.exe декомпилирован целиком Claude Opus 5.5 (со слов автора), 30 fps lock; на максимуме 17-20.
- Sims3DS: код в основном Claude. sms-3ds: почти весь код Claude. TP 3D (EstebanPdN): Codex+Claude, v1.0 30 fps, 303 замера.
- PuebloCTR (RE4 GC): пройдена до конца на New 3DS.
- Deckwalk (Lyaguf/kotor-2-3ds), MIT: нативный движок KOTOR II на 3DS, конвертер по chitin.key, интерпретатор NCS (src/ncs.c), Azahar-автотесты квестов до финала, русский текст/озвучка. ПРЯМОЙ ДОНОР ДЛЯ ВЕДЬМАКА 1.
- swkotor1-reconstruction (mattlgroff): KOTOR 1 «reported playable end to end», 1921 единица компиляции.
- xoreos (GPL): загрузчик model_witcher.cpp (1293 строки), area/module/creature; геймплея нет.
- so-loader-3ds (efimandreev0): загрузчик armv6 .so, со слов автора сырой. dead-space-3ds-port (IvaYar): Dead Space Mobile, оригинальный ARM .so на New 3DS; на железе ~1 кадр/5 с.
- DC-3DS (rzkowskii): 17 игр Dreamcast, 11 первых играбельных сборок, на консоли не запускались.
- Dolphin3DS (adh64): порт Dolphin на New 3DS, скорость в README не названа. ios3ds (devilAPI): iOS 4.2.1 нативно на Old 3DS.
- Witcher 2: tw2de_nx (Switch, рекомпиляция X360, issue о полном прохождении). Witcher 3: неофициальный Android-порт из Switch-версии (ixbt.games 22.12.2026).
- Поиск GitHub «witcher 3ds»: портов Ведьмака нет.

## Дополнение 2026-12-24: Asterix & Obelix XXL и страницы, открытые через Chrome
- PCGamingWiki: движок RenderWare; минимум Pentium III 700 МГц, 64 МБ RAM, 32 МБ VRAM, 663 МБ на диске. Настоящий исполняемый файл – GameModule.elb (в польской версии всё в exe). Розничная версия с TAGES; переиздание "World of Asterix" и русское издание отмечены отдельно, русское не запускается на 64-битной Windows.
- speedrun.com: QoL-патч AdrienTD (16:9, оконный режим, FOV, правый стик, чит на зелье, настройки в ini), XInput-патч, 64-битный патч, сохранения для практики, cheat tool.
- ModDB: карточка первой XXL удалена, модов нет.
- XXL Editor (MIT) читает KWN: сцены, столкновения, отряды, пути, события, текстуры, звук, экспорт DFF. Полной декомпиляции и порта на 3DS не найдено.
- capitalandcompute.net (12.10.2026): 100% matching с участием ИИ – Melee, Snowboard Kids 1/2; SM64 DS 99,9%. Snowboard Kids: 84 дня, около 4,8% коммитов с помощью эксперта.
- GameTechWiki: Cyano3DS (CyanogenMod 7.2 / Android 2.3.7), 0.2.0beta3; Android-Eclair-3DS alpha-1; m1-3ds (Sega Model 1); эмуляторы GameCube не рекомендованы.

## Решение по XXL (24.12.2026)
- Полный проходимый порт: перевод x86-кода оригинала (опора 3ds-d2), а не новый движок.
- Русский: PCGamingWiki и playground.ru: издание Акеллы – текст и субтитры русские, озвучка английская. Steam: у Romastered русского нет. Русскую озвучку нужно делать самим.
- aoxxl_coop (MIT): `docs/RESEARCH.md`, 537 КБ разбора кода игры; в ранней заметке мод ошибочно считался просто модом.
