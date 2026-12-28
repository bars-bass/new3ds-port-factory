# Contributing / Как помочь

New ports, fixes, tools, notes about the hardware and translations of the docs are all welcome. English and Russian are both fine.

Рад новым портам, исправлениям, инструментам, заметкам о железе и переводам документации. Можно писать по-русски и по-английски.

## Pull request

1. Fork the repository and create a branch. / Сделай форк и ветку.
2. A new port goes to `ports/<game>/` with a `README.md`: what works, what does not, how to build it from your own copy. / Новый порт кладётся в `ports/<игра>/` вместе с `README.md`: что работает, что нет, как собрать из своей копии.
3. Say how you tested it: emulator or real console, which model. / Напиши, как проверено: эмулятор или консоль, какая модель.
4. Add or update the card in `docs/landing/ports.json`, put your own screenshots in `docs/img/`, run `python docs/landing/build.py`. / Добавь или обнови карточку в `docs/landing/ports.json`, положи свои снимки в `docs/img/` и запусти `python docs/landing/build.py`.
5. If you learned something about the hardware, add it to `.claude/skills/port-3ds/problems.md`. / Новое о железе допиши в `problems.md`.

## Never commit / Никогда не добавляй

- game files, CIA, ROM or disc images, firmware, console keys / файлы игр, CIA, образы, прошивки, ключи консоли;
- code decompiled or translated from a game (the `build/` folder) / код, полученный из игры (папка `build/`);
- cracked executables or ways around copy protection / взломанные программы и способы обхода защиты;
- code without a licence that allows it, or without credit to its author / чужой код без подходящей лицензии и без указания автора;
- personal data: names, addresses, tokens, logs with local paths / личные данные: имена, адреса, токены, журналы с путями.
