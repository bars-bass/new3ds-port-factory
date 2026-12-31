# Contributing

New ports, fixes, tools, hardware notes, and documentation improvements are all welcome.

## Pull request

1. Fork the repository and create a branch.
2. Put a new port in `ports/<game>/` with a `README.md`: what works, what does not, and how to build it from your own copy.
3. State how you tested it: emulator or real console, and which model. `python tools/factory.py report JOB` prints the record of a job made with the factory.
4. Add or update the card in `docs/landing/ports.json`, put your own screenshots in `docs/img/`, and run `python docs/landing/build.py`.
5. If you learned something new about the hardware, add it to the `problems.md` of that machine's skill (`.claude/skills/port-3ds/` for the New 3DS), with an audit rule when a program can find it.
6. If you changed a tool or a file in `factory/`, run `python -m unittest discover -s tests`. GitHub runs the same.

By opening a pull request you agree that your contribution is published under the [MIT licence](LICENSE). If you add third-party code, list it in [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md).

## A new target machine

Follow [targets.md](.claude/skills/port-factory/targets.md): a pack in `factory/targets/`, a skill in `.claude/skills/port-<machine>/`, a small test program. `python tools/target.py validate <machine>` says what is missing. Numbers in `factory/machines.json` and in a pack need a source each.

## Results of jobs

`factory/outcomes.json` holds what was estimated before a job and what came of it. Add the row your job wrote, also when the port failed: failures are what the estimates learn from.

## Never commit

- game files, CIA, ROM or disc images, firmware, or console keys;
- code decompiled or translated from a game (the `build/` folder);
- cracked executables or ways around copy protection;
- third-party code without a compatible licence or without crediting its author;
- `factory/permissions.json` and `factory/jobs/` (git ignores both);
- personal data: names, addresses, tokens, or logs containing local paths.
