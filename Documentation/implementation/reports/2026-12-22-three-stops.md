# Three-stop routes and combat escapes, 2026-12-22

`python tools/check-navigation.py out/runs/20261222-190937-stationary 120000`

First 120 seconds of local four-bot spectator matches against [previous runs](2026-12-22-sequencing.md). Spawns, encounters and waypoint caches varied. Follow-ups include third stops. Count the same bot collecting its chosen item within 2600 ms before death.

| Map | Run | Pickups | Follow-ups | Third stops | Post-pickup return | All returns | Blocked ms | Combat blocked | Stalls | Circles | Shots |
|---|---|---|---|---|---|---|---|---|---|---|---|
| DM1 previous | 185307 | 25 | 2/4 | - | 4.64% | 2.57% | 384 | 0.59% | 0 | 3 | 345 |
| DM1 pilot | 185918 | 24 | 6/6 | 3/3 | 0% | 3.09% | 468 | 1.18% | 1 | 9 | 284 |
| DM1 retrace | 190241 | 32 | 6/6 | 1/1 | 0% | 2.35% | 120 | 0.24% | 1 | 6 | 327 |
| DM1 final | 191541 | 34 | 5/5 | 1/1 | 0.10% | 2.04% | 464 | 0.69% | 4 | 8 | 213 |
| DM3 previous | 185008 | 32 | 7/7 | - | 2.52% | 1.73% | 501 | 0.43% | 0 | 3 | 290 |
| DM3 delay | 190600 | 21 | 1/3 | 0/0 | 0.79% | 0.96% | 183 | 0.08% | 0 | 2 | 357 |
| DM3 final | 190937 | 29 | 1/1 | 0/0 | 1.26% | 1.63% | 577 | 0.10% | 1 | 3 | 275 |
| DM5 previous | 184029 | 54 | 15/15 | - | 2.84% | 2.27% | 200 | 0% | 0 | 5 | 193 |
| DM5 final | 191239 | 59 | 22/23 | 5/5 | 0.91% | 0.74% | 389 | 0.38% | 0 | 3 | 165 |

- DM1 pilot actor 3 collected 446, 445 and 442 in 351 ms at 14.981 s, reaching 126 HP and 200 armor. The pilot recorded 14 health pickups against 13 previously. Actor 4 barely moved at (2336,984,1459) despite changing commands.
- DM1 retrace reached four horizontal units within 500 ms on seven of nine attempts. Two fell short near (2395,980,1467) and (2423,980,1477). Only eight health pickups logged. Three more apparent 40 HP gains during combat crossed 100 HP before completion checks. The final build keeps checking active stops.
- DM1 final recorded 12 health pickups, five in the 443-446 cluster against four previously. Combat stops at 74.789 and 116.097 seconds raised HP from 92 to 132 and 60 to 100. All six retraces cleared four units within 500 ms. Combat blockage varied across retests (385/158407 and 817/117870 ms). Four stalls near X 2062 Z 1434 and X 2392 Z 1480 recovered.
- DM3 had six landings and three aborts with the longer delay. Ladder entry canceled actor 3's route to 417 after 33 ms. Allowing nearby stops before entry yielded nine landings across all four bots and one abort at 108.220 s, against seven landings and six aborts previously. No third stops attempted. One recovered stall at (2054,976,1731).
- DM5 completed 404-405-411 four times and 412-413-414 once. The missed 462-432 follow-up preceded 550 ms of returns. Combat blockage increased by 236 ms.
- All six runs passed spectator and waypoint reload checks with four parsed joins each. No archived dumps. Closed each game by runner and restored the isolated intro movies.
