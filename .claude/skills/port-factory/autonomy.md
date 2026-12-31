# Working without a person

A person fills in one file, once: `factory/permissions.json`. After that nobody is asked anything. `python tools/factory.py permissions --init` writes it with safe defaults; git ignores it. **The agent never edits it**: a permission you give yourself is none.

## The file

| Line | Default | What it allows |
|---|---|---|
| `download_toolchains` | no | installing the toolchain and the emulator a target pack names, from the address in the pack |
| `run_downloaded_programs` | no | running tools of others on this computer (recompilers, converters). Without it: build them from source you have read, or take a route without them |
| `write_to_console` | no | copying to a real console or its card, only the folder of this port |
| `commit` | yes | commits in this repository, own files only |
| `push` | no | pushing a branch, never the main one |
| `open_pull_request` | no | opening a pull request |
| `publish_release` | no | publishing a build. Only for games whose data is free; a package with game files never leaves the computer |
| `lift_demo_limits` | no | taking the time limit out of a demo program, only when a copy of the full game is named below |
| `budget` | 60 hours, 3 attempts per stage, 4 routes | when to stop. Hours are counted between commands; a pause above half an hour counts as half an hour |
| `copies` | none | the person's own games: `{"Name": {"path": "folder or image", "edition": "ps2"}}` |

Ask before the step: `python tools/factory.py may push` (exit code 0 yes, 4 no). A damaged file allows nothing. Getting round protection, looking for game files and publishing them cannot be allowed by any file.

## What replaces a question

Write every such decision down: `python tools/factory.py decide JOB --what ... --why ...`

| A person would have been asked | Do this |
|---|---|
| Which game? | `pick --start`: own copy or free data first, then the best chance |
| Which machine? | the one named; else a machine with a working target pack |
| Does a port exist? | `start` refuses when a playable one is there. Go on only with a reason (`--again`): it lacks sound, it is closed, it is on another model |
| Which route? | the first one of the list. Another one only with a reason: `use JOB R3 --why ...` |
| Whole game or a part? | the scope `strategy.py` gives: whole from 25%, one place from 20%, below that no start |
| No copy of the game? | do everything that needs none; then the job waits and you take the next one |
| Copy protection found? | the route ends. An edition without it, or not feasible |
| The toolchain is not here | allowed: install it as the pack says. Not allowed: end as `blocked`, name the exact thing |
| A console is needed for a test | allowed and at hand: test there. Else go on in the emulator; the release says "emulator only" |
| Something must be left out | measure first. Allowed only when the numbers are above the limit of the pack after every reduction. It goes into the list of the gate `first_place` and into the README. Walls, arrows, people and everything a player needs are never left out |
| Screens, buttons, 3D | the table `decisions` of the target pack; what is not there: as the nearest official game of that machine does it |
| Two ways look equal | the one that can be undone; then the cheaper one |
| Somebody else's changes are in the way | leave them. Work on your own branch or in your own folder |
| It does not work after all attempts | `fail` ends the route by itself and the next one begins. No route left: `finish` |
| May I publish? | `may push`, `may open_pull_request`, `may publish_release`. No: the finished work stays here and the job is still `released`; say what is left to do |

## Ways not to get stuck

- One change, one check. A second attempt must change the method; `fail` refuses the same method twice.
- A command that hangs is ended after its time limit. Start the emulator without window and sound, at most three at a time, and stop everything you started.
- A site that is silent is not waited for. The tools use their cache and go on.
- When two rules contradict each other, the stricter one holds.
