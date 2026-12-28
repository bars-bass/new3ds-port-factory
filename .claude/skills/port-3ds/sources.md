# Where the rules come from

Read on 27.12.2026. The rules are retold in our own words, code and texts were not copied. Check the licence before taking any code.

| Project | What is useful | Licence |
|---|---|---|
| [pocketport-anything](https://github.com/Alexispher/pocketport-anything) | a list of checks, lifetime of memory used by the GPU, frame measurements; its examples are not checked on a console | MIT |
| [sh23ds](https://github.com/ankushKun/sh23ds) (Silent Hill 2) | a robot for the whole game, a check of all 570 transitions, freeing after `C3D_FrameBegin` | GPL |
| [gta-san-andreas-3ds-port](https://github.com/CheatoOfficial/gta-san-andreas-3ds-port) | a journal of failed experiments, comparing functions, flushing the cache | PS2RC License |
| [P3P3DS](https://github.com/endercodezz/P3P3DS) (Persona 3) | core 2, "checked / assumption" labels, code size | GPL |
| [Persona2-Recomp-3ds-port](https://github.com/chenetulipe/Persona2-Recomp-3ds-port) | a set of checks before a release: no data means "not checked", not "passed" | MIT |
| [mw3ds](https://github.com/3ds-conspiracy/mw3ds) (Morrowind) | what to sacrifice for speed: light, distance, small things | GPL |
| [OOT-64-3DS-Port-ESP](https://github.com/LopezTutoriales/OOT-64-3DS-Port-ESP) | in-between frames, measurements by stage | none |
| [rt64-3ds](https://github.com/oneup03/rt64-3ds), [3D-Skills](https://github.com/oneup03/3D-Skills) | the 3D effect, choosing the screen plane | MIT |
| [PuebloCTR](https://github.com/lonelyversemaker/PuebloCTR), [HK3DS](https://github.com/silviognotti/HK3DS) | a crash log for the player, file layout | MIT |
| [REGTA-3DSPort-Complete](https://github.com/Epic0522/REGTA-3DSPort-Complete), [DarkSouls3DS](https://github.com/bukovinianforest/DarkSouls3DS) | shaking models, exiting through HOME, probes on the console | none |

GPL projects and projects without a licence: ideas only, do not move their code into our port.

Hardware documentation: [GBATEK, GPU pitfalls](https://problemkaputt.de/gbatek-3ds-gpu-pitfalls.htm); the other links are in `docs/links.md`.

## How much pocketport-anything would have helped

Compared with [problems.md](problems.md). It warns directly about our most expensive mistake: model memory was freed while the GPU was still drawing. It also has: an emulator does not replace a console, repeat entering and leaving while measuring memory, check for NaNs. It does not have: complete shader outputs, padding in vertices, `C3D_TexBind` with an empty texture, the priority of the music thread, delivering changes through Luma, false functions when translating x86, buttons, mods. Its translator does not understand 32-bit x86. Conclusion: it would not have solved most of our past problems, but it is useful for future ones. That is why comparing with it is mandatory: the order and the table are in [risks.md](risks.md).
