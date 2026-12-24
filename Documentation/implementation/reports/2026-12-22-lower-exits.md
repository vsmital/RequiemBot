# Lower rocket exits and combat recovery, 2026-12-22

`python tools/check-navigation.py out/runs/20261222-174935-stationary 120000`

First 120 seconds of local four-bot spectator matches against [previous runs](2026-12-22-escapes.md). Spawns, fights and saved waypoints varied. All three final matches used the same build.

| Map | Run | Pickups | Post-pickup return | All returns | Blocked ms | Combat blocked | Stalls | Circles | Shots |
|---|---|---|---|---|---|---|---|---|---|
| DM1 previous | 140625 | 26 | 0.15% | 1.49% | 513 | 0.36% | 2 | 6 | 256 |
| DM1 | 175256 | 21 | 0% | 3.58% | 966 | 0.34% | 3 | 8 | 129 |
| DM3 previous | 141337 | 27 | 1.23% | 1.35% | 458 | 0.26% | 1 | 3 | 424 |
| DM3 | 175549 | 31 | 6.45% | 2.46% | 299 | 0.12% | 0 | 5 | 374 |
| DM5 previous | 142018 | 34 | 3.85% | 2.24% | 440 | 0.65% | 0 | 6 | 262 |
| DM5 pilot | 174551 | 41 | 3.51% | 1.83% | 434 | 0.17% | 0 | 5 | 188 |
| DM5 | 174935 | 32 | 1.00% | 2.01% | 233 | 0.17% | 1 | 8 | 382 |

- DM5 pilot actor 3 took health at 20.081 s and circled near (2515,1057,1401) at 22.150 s. Avoidance repeatedly overrode the exit. Three returns occurred near ammo 451. Replaced the steering hint with two short paths. Only automated tests exercised the new ammo path.
- DM5 final had no lower corner visit in the comparison window. All eight circles were outside the rocket area. In extended play actor 2 used the new exit twice, crossing Z 1418 from Z 1404 in 1.13 s and 1.00 s at 142.107 and 154.485 s. The second visit ended in combat.
- DM1 recorded 200 ms blocked in 58.9 bot-seconds of combat movement against 532 ms in 146.5 previously. Too little difference in rates to establish improvement. Actor 4 recovered from three south ramp stalls between 37 and 47 s near X 2269-2281 Z 1669-1680.
- DM3 had five landings across four bots. Actor 1 aborted four times with visible contact before landing at 78.588 s. Post-pickup returns included (2190,976,1556), (2197,976,1512) and (2063,1040,1647).
- Four parsed joins per run. All spectator and waypoint reload checks passed. No archived dumps. Closed each process by runner and restored the isolated intro movies.
