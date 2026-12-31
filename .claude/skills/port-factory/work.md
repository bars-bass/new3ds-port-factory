# Stages 5 to 9: from code to a game

The pack's own skill says how things are done on that machine ([port-3ds](../port-3ds/SKILL.md), its stages 3 to 9). This chapter is what holds everywhere.

## The order inside each stage

1. Read the pack's `problems.md` and `families.md` for what you are about to touch.
2. Change one thing.
3. Audit, build, run. Evidence from before the last change of the code does not count, the gate checks the times.
4. Commit when a stage is done and `may commit` says yes: own files only.
5. Hand in the evidence and open the gate.

## Stage 5: `code`

Everything that can run on the PC runs there first: the game's code with empty drawing and sound, until its own main loop repeats. A comparison with the original (same input, same result) is worth more than a picture. Only then the target.

With open code, audit and build do not wait for the person's copy; the log of the main loop does.

## Stage 6: `picture`

Menu first, then the first place. A screenshot is evidence, a log line "frame drawn" is not. Look at every screenshot yourself: the tool only sees that it is not one flat colour. Sound is written to a file and compared in length and loudness. Every action has a button, and the log shows each was pressed.

## Stage 7: `first_place`

One place, whole: everything stands there, moves, sounds, and the place can be won and lost. A robot plays it (see [robot.md](../port-3ds/robot.md)): recorded input or simple rules, checks in the log, no person.

The list `missing` names everything that is simplified or frozen. An empty list needs the sentence "compared with the original in ...: nothing is missing".

If the scope is one place, this place is the product. Choose the first level, the one the game shows first, not the smallest one.

## Stage 8: `whole`

The robot goes through every level in one run. Count what it did not finish; the gate wants 0. Load a level twice and compare the memory. A fault in level 7 is a fault of the port, not of the robot, until the log shows otherwise.

## Stage 9: `speed`

Find the heaviest place by measuring all of them. The frame time is the average of its worst five seconds. **An emulator does not show the speed of a machine** unless its pack says so: then this gate proves only that the counted work (triangles, draw calls, memory) is inside the limits of the pack. Take the frame time from the pack's own calculation, write into the log how it was worked out, and say "speed not measured on the machine" in the README.

## When something fails

```bash
python tools/factory.py fail JOB --method "what was tried" --why "what was seen"
```

- An attempt is a method carried to its end, not one build that did not compile.
- Before the next one: look in `problems.md`, take a log, compare with the PC, read the documentation, ask Port Radar for someone who solved it.
- The next attempt changes the method. After the third the route ends by itself.
- Found the cause? Write it into the pack at once ([targets.md](targets.md), "Learning"), not at the end.
