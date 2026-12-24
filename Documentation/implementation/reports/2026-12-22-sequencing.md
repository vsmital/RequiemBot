# Pickup sequencing and combat movement, 2026-12-22

`python tools/check-navigation.py out/runs/20261222-184029-stationary 120000`

First 120 seconds of local four-bot spectator matches against [previous runs](2026-12-22-south-ramp.md). Spawns, encounters and saved waypoints varied. Only DM1 combat steering changed between builds. Pairs count matching second pickups by the same living bot within 2600 ms of selection. They are included in pickups.

| Map | Run | Pickups | Pairs | Post-pickup return | All returns | Blocked ms | Combat blocked | Stalls | Circles | Shots |
|---|---|---|---|---|---|---|---|---|---|---|
| DM1 previous | 181046 | 29 | - | 0.89% | 2.09% | 1087 | 0.55% | 1 | 6 | 278 |
| DM1 retreat | 184336 | 31 | 6/6 | 0.91% | 1.20% | 268 | 1.31% | 0 | 5 | 319 |
| DM1 wider probes | 184656 | 23 | 1/1 | 0% | 0.34% | 456 | 0.87% | 1 | 2 | 356 |
| DM1 sustained dodge | 185307 | 25 | 2/4 | 4.64% | 2.57% | 384 | 0.59% | 0 | 3 | 345 |
| DM3 previous | 181356 | 26 | - | 2.09% | 1.86% | 581 | 0.10% | 0 | 5 | 398 |
| DM3 | 185008 | 32 | 7/7 | 2.52% | 1.73% | 501 | 0.43% | 0 | 3 | 290 |
| DM5 previous | 182055 | 35 | - | 4.97% | 2.64% | 596 | 0.51% | 2 | 7 | 253 |
| DM5 | 184029 | 54 | 15/15 | 2.84% | 2.27% | 200 | 0% | 0 | 5 | 193 |

- DM1 actor 1 cycled through several directions near (2395,980,1464) at 33 seconds in the first test. Wider probes with a 110 ms delay still showed frequent changes. Within 350 ms of HP loss the checker counted 1526 of 2042 blocked combat ms in the first test and 987 of 1291 in the second. Timing alone cannot establish cause.
- DM1 sustained dodge recorded 1181 blocked ms in 198616 combat movement ms, 880 within 350 ms of HP loss. Clusters remained near (2327,984,1428) and (2191,1004,1430). Actors 2 and 4 missed follow-ups 444 and 446. All post-pickup returns occurred at 16-22 seconds for actors 4 and 1.
- DM3 had seven landings across all four bots and six aborted ladder approaches with visible opponents. Actor 4 aborted four times at 50.8-54.4 seconds and landed at 61.0. Post-pickup returns and combat blockage rose.
- DM5 actor 1 took health 462 then 432 at 61.592 and 100.330 seconds with gaps of 135 and 101 ms. Three circles near the rocket ramp included two height changes.
- All five runs passed spectator and waypoint reload checks with four parsed joins each. No archived crash dumps. Closed each game by runner and restored the isolated intro movies.
