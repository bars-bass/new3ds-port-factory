# New 3DS Port Factory

**An experiment: can AI agents port games to the New Nintendo 3DS on their own?**
This is only an attempt at an "AI factory" for autonomous ports, not a finished product. Things break, and most results are checked in an emulator first.

**Already ported:** Asterix & Obelix XXL, Asterix & Obelix XXL 2, Asterix at the Olympic Games. **In progress:** Gran Turismo 4 and Burnout 3: Takedown. Details for each port are in [the table](#порты).

New ports and improvements are very welcome: open a pull request. See [CONTRIBUTING.md](CONTRIBUTING.md).

> **No game files here.** No CIA, ROM, disc image, level, sound or code translated from a game. You need your own legal copy of every game, and copy protection is not bypassed.

---

**Эксперимент: могут ли ИИ-агенты сами переносить игры на New Nintendo 3DS?**
Это только попытка создать ИИ-фабрику по автономному портированию, а не готовый продукт. Что-то ломается, и большинство результатов проверено сначала в эмуляторе.

**Уже портированы:** Asterix & Obelix XXL, Asterix & Obelix XXL 2, «Астерикс на Олимпийских играх». **Сейчас в работе:** Gran Turismo 4 и Burnout 3: Takedown. Состояние каждого порта – в [таблице](#порты).

Буду рад новым портам и улучшениям проекта: присылайте pull request. Как это сделать, написано в [CONTRIBUTING.md](CONTRIBUTING.md).

> **Файлов игр здесь нет:** ни CIA, ни образов, ни уровней, ни звука, ни переведённого из игры кода. Для каждой игры нужна своя законная копия, защиту дисков проект не обходит.

## Как это работает

1. Агент читает скил [port-3ds](.claude/skills/port-3ds/SKILL.md): порядок работы, ограничения железа и список уже встреченных проблем.
2. [Переводчик](tools/x86aot/README.md) превращает машинный код Windows-игры (x86) в C для процессора консоли. Это происходит на твоём компьютере, из твоей копии.
3. [Слой совместимости](common/win32/README.md) заменяет Windows, Direct3D 9 и DirectSound.
4. [Робот](tools/robot.py) проходит игру в эмуляторе без окон и звука и ищет сбои.
5. Человек проверяет результат на настоящей консоли.

## Порты

**Уже портированы**

| Порт | Состояние на 28.12.2026 |
|---|---|
| [Asterix & Obelix XXL](ports/asterix-xxl/README.md) | Запускается на New 3DS; робот прошёл все шесть уровней в эмуляторе |
| [Asterix & Obelix XXL 2](ports/asterix-xxl2/README.md) | Полная игра (программа ПК-демо и данные своего диска PS2) работает в эмуляторе; целиком не пройдена, на консоли не проверена |
| [Asterix at the Olympic Games](ports/asterix-olympic/README.md) | Полная игра (программа ПК-демо и уровни своего диска) работает в эмуляторе; целиком не пройдена, на консоли не проверена |

**Сейчас в работе**

| Игра | Состояние |
|---|---|
| [Gran Turismo 4](ports/gt4/README.md) | Быстрая гонка играется в эмуляторе: 95 трасс, 722 машины, до 5 соперников; на консоли ещё не запускалась |
| [Burnout 3: Takedown](ports/burnout3/README.md) | Гонки, аварии и первые заезды карьеры играются в эмуляторе; на консоли ещё не запускалась. Здесь только слой 3DS: код игры чужой и без лицензии |

## Что где лежит

| Папка | Что внутри |
|---|---|
| [.claude/skills/port-3ds](.claude/skills/port-3ds/SKILL.md) | Скил для ИИ-агента: весь опыт портов |
| [tools](docs/tools.md) | Сборка, автотесты в эмуляторе, разбор форматов |
| [tools/x86aot](tools/x86aot/README.md) | Переводчик x86 в C |
| [common/win32](common/win32/README.md) | Замена Windows, Direct3D 9 и DirectSound |
| [common/platform-test](common/platform-test/tests/README.md) | Тест экрана, меню и кнопок |
| [common/level-view](common/level-view/README.md) | Показ уровня XXL без логики игры |
| [ports](ports) | Сами порты |
| [docs/research](docs/research) | Исследования |

```bash
python tools/fetch.py asterix-xxl          # исходники инструментов, точные версии
bash tools/build.sh platform-test          # сборка .3dsx, нужен devkitPro
python tools/emutest.py platform-test      # проверка в отдельной копии Azahar
```

Порт XXL из своего диска: [инструкция](ports/asterix-xxl/BUILD.md).

## Другие публичные репозитории

Проект опирается на чужую открытую работу. Код этих репозиториев сюда не скопирован: [tools/fetch.py](tools/fetch.py) скачивает нужное с сайта авторов, версии и лицензии записаны в [tools/manifest.json](tools/manifest.json).

| Зачем | Репозитории |
|---|---|
| Основа | [libctru](https://github.com/devkitPro/libctru), [Azahar](https://github.com/azahar-emu/azahar), [Luma3DS](https://github.com/LumaTeam/Luma3DS), [Project_CTR](https://github.com/3DSGuy/Project_CTR) |
| Перевод кода Windows-игр | [3ds-d2](https://github.com/exsilium/3ds-d2), [WinVita](https://github.com/Franckrst/WinVita) |
| Разбор движка XXL | [aoxxl_coop](https://github.com/Qupci/aoxxl_coop), [XXL-Editor](https://github.com/AdrienTD/XXL-Editor), [xxl-inspector](https://github.com/AdrienTD/xxl-inspector) |
| Правила для ИИ-агентов | [pocketport-anything](https://github.com/Alexispher/pocketport-anything), [sh23ds](https://github.com/ankushKun/sh23ds), [3D-Skills](https://github.com/oneup03/3D-Skills) |
| Другие порты на 3DS | [PuebloCTR](https://github.com/lonelyversemaker/PuebloCTR), [mario-kart-64-3ds](https://github.com/EstebanPdN/mario-kart-64-3ds), [kotor-2-3ds](https://github.com/Lyaguf/kotor-2-3ds), [NFSHP2-3DS](https://github.com/Octoblimp/NFSHP2-3DS) |

Полный список: [docs/links.md](docs/links.md).

## Права

Адреса и поля движка XXL взяты из xxl-inspector (Adrian Geuss) и aoxxl_coop (Qupci), формат файлов уровней описан в XXL-Editor (AdrienTD); все три проекта под лицензией MIT. Файлы установщика InstallShield разбираются по описанию проекта [unshield](https://github.com/twogood/unshield) (MIT).

Неофициальный фанатский проект. Он не связан с Nintendo, правообладателями «Астерикса», издателями и разработчиками игр. Названия и товарные знаки принадлежат их владельцам.
