# Contributing

New ports, fixes, tools, hardware notes, and documentation improvements are all welcome.

## Pull request

1. Fork the repository and create a branch.
2. Put a new port in `ports/<game>/` with a `README.md`: what works, what does not, and how to build it from your own copy.
3. State how you tested it: emulator or real console, and which model.
4. Add or update the card in `docs/landing/ports.json`, put your own screenshots in `docs/img/`, and run `python docs/landing/build.py`.
5. If you learned something new about the hardware, add it to `.claude/skills/port-3ds/problems.md`.

## Never commit

- game files, CIA, ROM or disc images, firmware, or console keys;
- code decompiled or translated from a game (the `build/` folder);
- cracked executables or ways around copy protection;
- third-party code without a compatible licence or without crediting its author;
- personal data: names, addresses, tokens, or logs containing local paths.
