# Откуда правила

Прочитано 27.12.2026. Правила пересказаны своими словами, код и тексты не копировались. Перед тем как брать код, проверить лицензию.

| Проект | Что полезного | Лицензия |
|---|---|---|
| [pocketport-anything](https://github.com/Alexispher/pocketport-anything) | список проверок, время жизни памяти под чипом, замеры кадра; примеры на консоли не проверены | MIT |
| [sh23ds](https://github.com/ankushKun/sh23ds) (Silent Hill 2) | робот на всю игру, проверка всех 570 переходов, освобождение после `C3D_FrameBegin` | GPL |
| [gta-san-andreas-3ds-port](https://github.com/CheatoOfficial/gta-san-andreas-3ds-port) | журнал неудачных опытов, сверка функций, сброс кэша | PS2RC License |
| [P3P3DS](https://github.com/endercodezz/P3P3DS) (Persona 3) | ядро 2, пометки «проверено / предположение», размер кода | GPL |
| [Persona2-Recomp-3ds-port](https://github.com/chenetulipe/Persona2-Recomp-3ds-port) | набор проверок перед выпуском: нет данных – значит «не проверено», а не «прошло» | MIT |
| [mw3ds](https://github.com/3ds-conspiracy/mw3ds) (Morrowind) | чем пожертвовать ради скорости: свет, даль, мелочи | GPL |
| [OOT-64-3DS-Port-ESP](https://github.com/LopezTutoriales/OOT-64-3DS-Port-ESP) | промежуточные кадры, замеры по этапам | нет |
| [rt64-3ds](https://github.com/oneup03/rt64-3ds), [3D-Skills](https://github.com/oneup03/3D-Skills) | 3D-эффект, подбор плоскости экрана | MIT |
| [PuebloCTR](https://github.com/lonelyversemaker/PuebloCTR), [HK3DS](https://github.com/silviognotti/HK3DS) | журнал сбоя для игрока, раскладка файлов | MIT |
| [REGTA-3DSPort-Complete](https://github.com/Epic0522/REGTA-3DSPort-Complete), [DarkSouls3DS](https://github.com/bukovinianforest/DarkSouls3DS) | дрожание моделей, выход через HOME, пробы на консоли | нет |

GPL и проекты без лицензии: только идеи, код в наш порт не переносить.

Документация железа: [GBATEK, ловушки видеочипа](https://problemkaputt.de/gbatek-3ds-gpu-pitfalls.htm), остальные ссылки – в `docs/links.md`.

## Насколько помог бы pocketport-anything

Сверено с [problems.md](problems.md). Прямо предупреждает о самой дорогой нашей ошибке: память моделей отдавали, пока чип ещё рисовал. Ещё в нём есть: эмулятор не заменяет консоль, повторять вход и выход с замером памяти, проверять не-числа. Нет: полных выходов шейдера, пропусков в вершинах, `C3D_TexBind` с пустой картинкой, ранга потока музыки, доставки правок через Luma, ложных функций при переводе x86, кнопок, модов. Его переводчик не понимает 32-битный x86. Вывод: большую часть прошлых проблем он бы не решил, но полезен для будущих. Поэтому сверка с ним обязательна: порядок и таблица – в [risks.md](risks.md).
