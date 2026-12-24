# Combat obstacles and pickup exits, 2026-12-22

`python tools/check-navigation.py out/runs/20261222-130353-stationary 120000`

First 120 seconds of local four-bot spectator matches. Recomputed [previous samples](2026-12-22-shaft.md) with the same checker. Spawns, fights and saved waypoints varied. Only DM5 changed after the pilots.

| Map | Run | Pickups | Post-pickup return | All returns | Blocked ms | Combat blocked | Stalls | Circles | Shots |
|---|---|---|---|---|---|---|---|---|---|
| DM1 previous | 121637 | 34 | 3.91% | 3.77% | 65 | 0.48% | 0 | 5 | 431 |
| DM1 | 125219 | 22 | 3.18% | 2.41% | 64 | 0.16% | 2 | 4 | 260 |
| DM3 previous | 120614 | 30 | 0.64% | 0.23% | 310 | 0.11% | 0 | 3 | 275 |
| DM3 | 125520 | 25 | 4.54% | 1.14% | 134 | 0.24% | 1 | 5 | 375 |
| DM5 previous | 122354 | 41 | 2.22% | 3.21% | 1285 | 0.26% | 2 | 4 | 233 |
| DM5 pilot | 124924 | 40 | 2.03% | 2.32% | 488 | 0.00% | 0 | 11 | 150 |
| DM5 repeat | 125818 | 31 | 4.11% | 1.98% | 467 | 0.09% | 2 | 7 | 225 |
| DM5 final | 130353 | 33 | 0.99% | 1.79% | 517 | 0.92% | 0 | 9 | 301 |

- Post-pickup return measures the share of moving time spent revisiting a position during the three seconds after collection. Return and blocked ms exclude raised weapons. Combat blocked measures movement commands within 300 ms of visible contact, including raised weapons, with displacement within 1.3 units for at least 300 ms. The measures overlap. Stalls count recovery triggers.
- DM1 and DM3 recovered from all three stalls within two seconds. DM3 had six ladder landings across four bots and two aborts.
- DM5 repeat actor 1 selected a 166-unit trip 718 ms after collection. Actors 3 and 4 stalled near X 2103 Z 1585 at 62.6 and 175.8 seconds. Actor 1 snagged twice near X 2380 Z 1475. Final actors 1 and 2 still reversed briefly near the drop. Actor 2 cleared the bend at 73.6 seconds. Observed crossings at the original slope went east. Only unit tests covered westbound steering.
- DM5 final combat blockage included 401 ms near (2327,1024,1610) and 351 ms near (2477,1056,1532). No consistent combat improvement across maps.
- All five runs passed spectator and waypoint reload checks. No archived dumps. Closed each game by runner and restored the isolated intro movies.
