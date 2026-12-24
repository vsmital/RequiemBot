# Shared exploration, 2026-12-21

`python tools/check-navigation.py out/runs/20261221-164153-stationary 120000`

Local D3D, four bots, spectator throughout. All three archived runs passed check-spectator. Movement and pickups use the first 120 seconds. Nodes and directed links use the last save at 132–136 seconds. Up/down count starts with at least 12 units of reachable elevation change after independent reload.

| Map | Run | Initial nodes | Saved | Links | Up/down | Pickups | Circles | Return | Blocked ms |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|
| DM1 | 162858 | 116 seeded | 575 | 1493 | 305/343 | 24 | 6 | 2.57% | 1125 |
| DM3 | 164534 | 623 loaded | 747 | 2352 | 335/421 | 29 | 8 | 3.49% | 704 |
| DM5 | 164153 | 592 loaded | 828 | 2157 | 365/472 | 25 | 6 | 4.35% | 1440 |

- DM1 pilot 162646 recorded four initial spawn drops. Version RQB2 waits for settling. Only the seeded drop remained at five seconds.
- DM3 163241 and 163514 and DM5 163829 switched to active play. Excluded from spectator comparisons. Their bot tracks supplied the restart caches. DM3 loaded 399 then 623 nodes. DM5 loaded 592.
- DM5 actor 2 pursued 424 from 30570 to 38695 ms, descended 32 units on a 22-point route and gained ammo from 10 to 20. Actor 4 left a 115-point route early.
- Directed paths from the bottom reach the top sampled elevation on DM1 and DM5. DM3 reaches only 1000.625 from 976, below 1024. No confirmed cross-floor collection on DM1 or DM3 in these runs.
- Versus 160900, 161229 and 161551, return fell on DM1 and rose on DM3 and DM5. Circles rose on DM1 and DM3 and held steady on DM5. One sample per map with different starting coverage.
