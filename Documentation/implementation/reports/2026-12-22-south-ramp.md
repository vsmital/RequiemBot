# South ramp and route selection, 2026-12-22

`python tools/check-navigation.py out/runs/20261222-181046-stationary 120000`

First 120 seconds of local four-bot spectator matches against [previous runs](2026-12-22-lower-exits.md). Spawns, combat and saved waypoints varied. Only DM5 exit handling changed for the retest.

| Map | Run | Pickups | Post-pickup return | All returns | Blocked ms | Combat blocked | Stalls | Circles | Shots |
|---|---|---|---|---|---|---|---|---|---|
| DM1 previous | 175256 | 21 | 0% | 3.58% | 966 | 0.34% | 3 | 8 | 129 |
| DM1 | 181046 | 29 | 0.89% | 2.09% | 1087 | 0.55% | 1 | 6 | 278 |
| DM3 previous | 175549 | 31 | 6.45% | 2.46% | 299 | 0.12% | 0 | 5 | 374 |
| DM3 | 181356 | 26 | 2.09% | 1.86% | 581 | 0.10% | 0 | 5 | 398 |
| DM5 previous | 174935 | 32 | 1.00% | 2.01% | 233 | 0.17% | 1 | 8 | 382 |
| DM5 pilot | 181701 | 41 | 4.98% | 3.45% | 914 | 1.00% | 1 | 9 | 153 |
| DM5 retest | 182055 | 35 | 4.97% | 2.64% | 596 | 0.51% | 2 | 7 | 253 |

- DM1 actors 1 and 3 climbed the south bend at 41-44 and 76-79 seconds. Actor 2 repeated at 124-128 seconds. No stalls there. Only automated tests covered descent. Actor 3 stalled at (2063,1004,1433) at 100.413 seconds and recovered.
- DM3 had five landings across all four bots and two aborted approaches. Returns included (2155,976,1664) and (2202,976,1518).
- DM5 pilot actor 4 took rockets at 39.004 seconds and triggered loop recovery while moving west at 40.005. The same bot left the ammo alcove through Z 1376 at 52.073.
- DM5 retest actor 2 took health 462 and 432 at 31.686 and 33.004 seconds, reaching 73 then 113 HP. It turned back between stops and circled near (2510,1057,1402). Actor 3 retraced the upper lane westward from X 2582 to X 2526 at 62-65 seconds. The unchanged checker counts useful returns too. Post-pickup backtracking remained higher on DM5.
- All four spectator and waypoint reload checks passed with four parsed joins per run. No archived dumps. Closed each game by runner and restored the isolated intro movies.
