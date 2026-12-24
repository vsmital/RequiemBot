# Shared navigation on DM1, DM3 and DM5

`python tools/check-navigation.py out/runs/20261221-160900-stationary 120000`

Local spectator, four bots, first 120 seconds. All four synchronized, moved, fired and respawned on each map. DM3 and DM5 used no seeded routes.

| Map | Run | Circles | Return | Blocks | Blocked ms | Pickups | Shots |
|---|---|---:|---:|---:|---:|---:|---:|
| DM1 previous | 153215 | 5 | 3.28% | 4 | 286 | 22 | 302 |
| DM1 | 160900 | 4 | 4.18% | 6 | 800 | 14 | 176 |
| DM3 previous | 155108 | 6 | 2.92% | 7 | 2353 | 38 | 246 |
| DM3 | 161229 | 7 | 2.66% | 4 | 958 | 25 | 202 |
| DM5 | 161551 | 6 | 1.88% | 6 | 516 | 26 | 387 |

Return measures time near a recent position after an excursion. Blocks measure negligible displacement for 300 ms during movement input and include other obstructions. Single runs with differing spawns and combat cannot establish a consistent reduction in circling or backtracking.
