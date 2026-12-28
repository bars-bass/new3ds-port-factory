# Main session notes (pages opened directly unless stated otherwise)

- New 3DS memory: `APPMEMTYPE 6` = 124 MB, `7` = 178 MB (3dbrew `Memory_layout`).
- Halo3DS (`Generalkidd/Halo3DS`, OpenCE base): Xbox 64 MB -> 3DS. Campaign, 20–30 fps on New 3DS per author (FRVR); README: Old and New. Refutes the "Xbox = hypothesis" claim in the artifact.
- MaxPayn3DS (`regularfoot`): Max Payne using Xbox data, Old/New 3DS.
- DarkSouls3DS (`bukovinianforest`): DSR converter + new runtime, PoC; latest version "not tested on a console yet".
- WoW3DS (`ponuno`): WoW 1.12.1 client, 178 MB and 124 MB CIAs, PC converter.
- NFSUG-3DS (`Octoblimp`): `Speed.exe` fully decompiled by Claude Opus 5.5 (per author), 30 fps lock; 17–20 at max settings.
- Sims3DS: code mostly Claude. `sms-3ds`: almost all code Claude. TP 3D (`EstebanPdN`): Codex+Claude, v1.0 30 fps, 303 measurements.
- PuebloCTR (RE4 GC): completed end-to-end on New 3DS.
- Deckwalk (`Lyaguf/kotor-2-3ds`), MIT: native KOTOR II engine on 3DS, `chitin.key` converter, NCS interpreter (`src/ncs.c`), Azahar quest autotests to the finale, Russian text/audio. DIRECT DONOR FOR THE WITCHER 1.
- `swkotor1-reconstruction` (`mattlgroff`): KOTOR 1 "reported playable end to end", 1,921 translation units.
- `xoreos` (GPL): `model_witcher.cpp` loader (1,293 lines), area/module/creature; no gameplay.
- `so-loader-3ds` (`efimandreev0`): ARMv6 `.so` loader, early/raw per author. `dead-space-3ds-port` (`IvaYar`): Dead Space Mobile, original ARM `.so` on New 3DS; ~1 frame/5 s on hardware.
- `DC-3DS` (`rzkowskii`): 17 Dreamcast games, 11 initial playable builds, never run on console.
- `Dolphin3DS` (`adh64`): Dolphin port to New 3DS, speed not stated in README. `ios3ds` (`devilAPI`): native iOS 4.2.1 on Old 3DS.
- Witcher 2: `tw2de_nx` (Switch, X360 recompilation, issue about full playthrough). Witcher 3: unofficial Android port from the Switch version (ixbt.games 22.12.2026).
- GitHub search "witcher 3ds": no Witcher ports exist.

## Addendum 2026-12-24: Asterix & Obelix XXL and pages opened in Chrome
- PCGamingWiki: RenderWare engine; minimum Pentium III 700 MHz, 64 MB RAM, 32 MB VRAM, 663 MB disk. Real executable is `GameModule.elb` (Polish release bundles everything in the exe). Retail has TAGES DRM; "World of Asterix" reissue and the Russian release are listed separately, and the Russian release does not launch on 64-bit Windows.
- speedrun.com: AdrienTD QoL patch (16:9, windowed mode, FOV, right stick, potion cheat, ini config), XInput patch, 64-bit patch, practice saves, cheat tool.
- ModDB: the first XXL page was deleted, no mods.
- XXL Editor (MIT) reads KWN: scenes, collisions, squads, paths, events, textures, audio, DFF export. No full decompilation or 3DS port found.
- capitalandcompute.net (12.10.2026): 100% matching with AI assistance — Melee, Snowboard Kids 1/2; SM64 DS 99.9%. Snowboard Kids: 84 days, ~4.8% of commits with expert help.
- GameTechWiki: Cyano3DS (CyanogenMod 7.2 / Android 2.3.7), 0.2.0beta3; Android-Eclair-3DS alpha-1; m1-3ds (Sega Model 1); GameCube emulators not recommended.

## Decision on XXL (24.12.2026)
- Full completable port: translate the original x86 binary (inspired by `3ds-d2`) rather than writing a new engine.
- Russian localization: per PCGamingWiki and playground.ru, the Akella release has Russian text/subtitles and English voices; Steam Romastered has no Russian. Russian voiceover must be synthesized ourselves.
- `aoxxl_coop` (MIT): `docs/RESEARCH.md`, 537 KB of game reverse engineering; an earlier note mistakenly treated it as just a mod.
