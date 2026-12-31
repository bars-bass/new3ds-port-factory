# Stages 2 and 4: chances, routes, cheap experiments

```bash
python tools/strategy.py "GAME" --target MACHINE     # look without beginning a job
python tools/factory.py status JOB                   # the same inside a job, with what was found out since
```

## The chance

Two numbers: the **whole game**, and **one place** of it that can be played. Each is a sum of parts you can check: the machine (how many times too weak in graphics and memory), whether others went this way, the work that exists, the tools of each step, the length of the way, how sure the route is. `tools/strategy.py` prints the parts of the best route.

- It is an estimate to compare routes with, not a measured success rate. Say so whenever you pass it on.
- Every open step costs. No route is thrown away because it is long.
- A game that is far too heavy keeps a low number for the whole and may still have a good one for one place.
- A new graphics chip or more memory than the original needs gives no extra points: enough is enough.
- The table of machines (`factory/machines.json`) says for each number whether it was published, reported or estimated. Correct a row only together with its source.

**A judgement of your own** belongs into the facts or into a measurement, not into the number. `test JOB budget --pass --gap power=3,ram=1.5 --file LOG` replaces the guess about the machine: how many times too weak it is after the reductions you chose. Both numbers must stand in the log.

## Choosing

1. Routes are ordered by 0.6 x whole + 0.4 x one place, then by the hours of their experiments.
2. Scope: whole game from 25%, else one place from 20%, else no start.
3. One place is always the fallback. When the whole game fails after `first_place`, the job goes on to release that place.
4. At least two routes stay alive until stage 4 has shown one of them to be right. A single route needs a written reason.

## Cheap experiments first

`next` gives them in the right order: what needs no copy of the game first, then by hours. Each one can end the route. Run it to find out, not to make it pass:

1. Write down before the run what result would end the route (the line `It ends it when`).
2. Spend at most twice the hours it names. No answer in that time is a `--fail` for a tool nobody else has used, and a new method otherwise.
3. Keep the log. `--pass` and `--fail` both want it.

A passed experiment replaces a guess: an unknown tool that translated this very program counts as a proven one.

## When a route ends

| Reason | Who decides |
|---|---|
| an experiment failed | `test ... --fail` |
| three different attempts at one stage failed (`budget.attempts`) | `fail` |
| its chance for the scope fell below 10% | the tool, after every experiment, attempt and gate |
| its outside code may not be used | `part` |

Then: `plan` asks the catalogue again, the next route takes over at stage 4, and what was learned stays (target pack, facts, causes). After four routes (`budget.routes`) or without any left the job ends as `not_feasible` with the list of reasons. That is a result, not a failure: the next person need not try it again.

Do not hold on to a route because of the work already in it.

## After the job

The end of a job writes what was said before the work and what happened into `factory/outcomes.json`. `python tools/chance.py --calibrate` compares them; new estimates move by the average miss, at most 10 points, and little while there are few jobs. Jobs that ended as `blocked` do not count. The file starts empty: so far the estimates have not been checked against finished jobs.
