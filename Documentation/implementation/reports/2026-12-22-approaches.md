# Pickup routes and ladder approaches, 2026-12-22

`python tools/check-navigation.py out/runs/20261222-090344-stationary 120000`

First 120 seconds of local four-bot spectator matches against [previous samples](2026-12-21-returns.md). Spawns and saved waypoint coverage varied. Return measures the share of tracked movement time spent near a position revisited after an excursion. Circles include combat.

| Map | Run | Return | Circles | Pickups | Blocked ms | Shots |
|---|---|---|---|---|---|---|
| DM1 | 090344 | 2.09% to 1.81% | 7 to 6 | 20 to 24 | 266 to 473 | 275 |
| DM3 | 090035 | 2.51% to 1.45% | 3 to 4 | 21 to 28 | 2577 to 1189 | 395 |
| DM5 | 090734 | 2.97% to 2.50% | 5 to 4 | 32 to 28 | 885 to 118 | 294 |

- DM1 recorded one circle in the previous lower-floor cluster at 39738 ms after a cut to target 416 and a diversion. Actors 2 and 1 circled at 83750 and 83899 ms following mutual pursuit. Actor 1 blocked twice near (2151,1004,1428).
- DM3 actors 1, 3, 4, 4 and 2 exited the shaft at 16500, 29612, 52369, 99505 and 107223 ms. No shaft abort or blockage recorded. Two upper-floor blocks near X 2183, Y 1040, Z 1612 and 1650.
- DM5 recorded circles after diversions at 3828 and 69949 ms, evasion at 39468 ms and pursuit at 49935 ms. The separate steering monitor flagged seven loops and one stall. Seven recoveries reached ten units within two seconds. The final loop at 118981 ms had only 1019 ms left in the sample.
- All three archives passed spectator and saved waypoint reload checks. No new crash dumps. The isolated test copy's opening videos were restored.
