# DM7 climbs and corridor tests, 2026-12-23

`python tools/check-navigation.py out/runs/20261223-160053-stationary 120000`

[Four local bots and spectator host](../../testing.md#private-spectator-navigation-on-dm1-through-dm7). Compare the first 120 seconds with [previous runs](2026-12-23-walkway.md). Spawns varied and learned caches grew. Last saves include extra time. Return includes intentional reversals.

| Map | Run | Nodes retained to saved | Pickups | Encounters | Shots | Return | Stalls | Possible circles |
|---|---|---|---:|---:|---:|---:|---:|---:|
| DM2 | 155636 | 627 to 642 | 46 | 15 | 327 | 7.09% | 1 | 16 |
| DM6 pilot | 155246 | 1167 to 1204 | 30 | 12 | 216 | 3.46% | 2 | 9 |
| DM6 final | 160053 | 1204 to 1242 | 32 | 13 | 188 | 3.29% | 2 | 4 |
| DM7 | 154828 | 468 to 532 | 89 | 43 | 472 | 2.88% | 1 | 9 |

- DM2 lower lane steering activated for actors 4, 1 and 3. No corridor stalls. One stall at (2041,942,1431). Both ladders worked. Western returns increased. The previous 662 nodes included 35 isolated points removed on load. The archive has 3600 directed links, up from 3298. Ignoring direction, the main group grew from 624 to 639 and a separate group of three remained. The last live survey counted five more nodes than the compacted file.
- DM6 pilot had no upper recovery. Two stalls at Z 2151 occurred at 113 and 146 seconds. Replaying the previous east corner exposed conflicting turn thresholds. After aligning both thresholds, actor 3 stalled at 12004 ms, followed the exit at 12441 ms and reached Z 2004 at 13906 ms. Upper stalls fell from three to one. The other stall was at (2199,1012,2015).
- DM7 actor 2 climbed at X 2072 with contact at Y 1028.5 and 1034, landing at 85892 ms. Additional landings there at 122479 and 162190 ms. Actor 1 climbed at X 1959 with contact at Y 1027.62 and 1033.38, landing at (1958.62,1040,1476.75) at 197653 ms. One stall near (1978,1040,1572).
- All matches verified local hosting, four joins, movement and firing. Spectator checks and archived cache reloads passed. No dumps archived. Hosts stopped by PID. Restored isolated movies and verified preset hashes.
