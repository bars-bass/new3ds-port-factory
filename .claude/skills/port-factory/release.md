# Stages 10 and 11: package and release

## `package`

1. Clean build without test keys, version set.
2. Audit of the finished files as the pack says.
3. Install **exactly this file** in the emulator, start it, play the first minute, take the screenshot.

A package that holds files of the game stays on the person's computer. Only packages of games with free data may be published, with their licences and names inside.

## `release`

`ports/<game>/README.md` says, in plain words:

- what works and what does not;
- where it was tested. Without a real console the words **emulator only** stand there;
- "one place" or "demo" when it is not the whole game, and which place;
- how to build it from your own copy, or from free data and where its licence stands;
- whose work it builds on, with licences.

`python tools/factory.py report JOB` prints the record of the job (routes, evidence, attempts, decisions) without paths and names: put it at the end of that README. The gate looks for these things and for game files, keys, addresses and home folders in the port's folder.

Then, each only if allowed: commit, `may push`, `may open_pull_request`, `may publish_release`. A pull request follows `.github/pull_request_template.md`. For the New 3DS also the card on the project page ([landing.md](../port-3ds/landing.md)).

`released` means: built, packaged and tested here. It does not mean published. Say which of the two it is.

## A person plays it

This is welcome and never waited for. When somebody has played the package on a real console:

```bash
python tools/factory.py confirm JOB --console "New 3DS XL" --note "what was played and what was seen"
```

Change "emulator only" in the README after that, not before. If they found faults, start a new job on this port with `--again`.

## What goes back into the factory

- causes: in the target pack, checked by the gate;
- the estimate and the result: `factory/outcomes.json`, written by the tool. Commit it with the port;
- a tool that helped and is not in Port Radar: tell its catalogue through its own page, if a person wants to; the factory sends nothing.
