# Инструменты

Подробные разборы: [A – Android, виртуальные машины, эмуляторы](research/A-android-vm-emu.md), [B – рекомпиляция, декомпиляция, графика](research/B-recomp-decomp-gfx.md). Точные версии исходников: [manifest.json](../tools/manifest.json).

| Откуда портируем | Чем | Где читать |
|---|---|---|
| Игра для Windows (x86) | 3ds-d2, WinVita, pcrecomp, XRC | B §1 «PC x86», A §5 |
| Движок RenderWare | librw + бэкенд PICA200 из REGTA | manifest.json |
| GameCube, Wii | декомпиляции, рекомпиляторы PPC | B §1 «GameCube / Wii» |
| PS2, PSP, Dreamcast | рекомпиляторы под ПК, бэкенда 3DS нет | B §1 |
| Xbox | xboxrecomp, пример Halo3DS | B §1 «Xbox» |
| N64, PS1 | самые готовые наборы | B §1 |
| Android | загрузчики `.so` только для старых armeabi + GLES1 | A §1 |
| GameMaker, LÖVE, Java, ScummVM | готовые среды | A §2 |
| Модели, текстуры, звук, видео | tex3ds, конвертеры, кодеки | B §3 |
| Проверка | Azahar, `tools/emutest.py` | A §4 |

## Свои

- `tools/build.sh ИМЯ` – сборка. Общие правила в `tools/port.mk`.
- `tools/emutest.py ИМЯ СЦЕНАРИЙ` – сценарий, проверки и снимки экрана в отдельной копии Azahar.
- `tools/fetch.py` – исходники на закреплённых версиях.
- `tools/iso.py`, `tools/iscab.py` – распаковка образа диска и установщика InstallShield без запуска.
- `ports/asterix-xxl/build.py` – всё сразу, от образа диска до CIA ([инструкция](../ports/asterix-xxl/BUILD.md)).
- `common/win32/cia.py` – упаковка собранного порта в CIA, со всей игрой внутри или с файлами на SD (`--sd`).
- `tools/kit.py` – ищет devkitPro: переменная `DEVKITPRO`, папка рядом с `my-ports`, обычные места.
- `tools/getbin.py` – скачивает makerom, bannertool и модель голосов, сверяет SHA-256.
- `tools/rws2wav.py`, `tools/akella_text.py` – голоса и русский текст XXL.
- `tools/rws.py` – музыка XXL (стерео) и данные для проверки звука. Реплики по отдельным файлам режет `rws2wav.py`.
- `tools/quiet.py` – отключает звук в тестовом Azahar, его зовут `emutest.py` и `emu.py`.
- `tools/speech_map.py`, `speech_pack.py`, `voice.py`, `voice_mod.py` – русская озвучка XXL: связь реплик с субтитрами, запись в формат игры, голоса, мод.
- `tools/speech_text.py`, `speech_who.py` – сверка: что сказано в оригинале и чей это голос.

## CIA: версии

| Что | Откуда | Лицензия | SHA-256 архива для Windows |
|---|---|---|---|
| makerom 0.19.0 | [Project_CTR](https://github.com/3DSGuy/Project_CTR/releases/tag/makerom-v0.19.0) | MIT | `88df4455e60556374e202d507f54ee03fac7493ec9554ab853157524b6d69db0` |
| bannertool 1.2.3 | [3ds-bannertool](https://github.com/carstene1ns/3ds-bannertool/releases/tag/1.2.3) | MIT | `d0f277bd875e2ad411844378155d27afe124780fcccbd81d9a594e886e2dd3c4` |

На Linux и macOS обе программы собираются из исходников тех же версий (`tools/getbin.py`, там же суммы архивов): готовые требуют glibc 2.38. Linux проверен, macOS нет. Title ID порта – `000400000FB3A100`.

## Озвучка: версии

Ставится в отдельную папку `tools/_venv_voice` (1,3 ГБ, в git не входит): `python -m venv tools/_venv_voice`, затем `pip install numpy scipy faster-whisper==1.2.1 silero-stress==1.5 torch==2.16.0+cpu --extra-index-url https://download.pytorch.org/whl/cpu`.

| Что | Откуда | Лицензия | SHA-256 или версия |
|---|---|---|---|
| Silero `v5_cis_base` | [models.silero.ai](https://models.silero.ai/models/tts/ru/v5_cis_base.pt), [описание](https://github.com/snakers4/silero-models) | MIT (только `base`, остальные модели некоммерческие) | `ba41b18f6a707ad93605a162998865e7c087153d2e010a26dd02229dab0e672a` |
| silero-stress, ударения | [GitHub](https://github.com/snakers4/silero-stress) | MIT | 1.5 |
| faster-whisper, проверка речи | [GitHub](https://github.com/SYSTRAN/faster-whisper) | MIT | 1.2.1, модели `base` и `base.en` |

Модель голосов положить в `build/voice/v5_cis_base.pt`. Для самой озвучки хватает `tools/requirements-voice.txt`: всё это ставит `build.py --voice`.
