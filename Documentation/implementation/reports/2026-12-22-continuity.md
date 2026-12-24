# Route continuity, 2026-12-22

`python tools/check-navigation.py out/runs/20261222-101215-stationary 120000`

First 120 seconds of each four-bot spectator match, compared with [previous runs](2026-12-22-pursuit.md) using the same checker. Spawns and saved waypoints varied. DM1 preceded the DM3-specific changes.

| Map | Run | Optional goals | Repeats | Pickups | Circles | Return | Blocked ms | Shots |
|---|---|---|---|---|---|---|---|---|
| DM1 | 095211 | 54 to 65 | 8 to 0 | 18 to 31 | 9 to 8 | 4.76% to 2.79% | 583 to 184 | 322 |
| DM3 | 100914 | 54 to 49 | 7 to 0 | 22 to 22 | 5 to 3 | 3.17% to 2.13% | 451 to 922 | 317 |
| DM5 | 101215 | 81 to 78 | 7 to 0 | 35 to 37 | 7 to 6 | 4.35% to 2.74% | 736 to 50 | 349 |

- A repeat is a new `loop=goal` for the same bot and item within 22 seconds, still over 32 units away and less than 25 units closer. Separate resupply and shaft stop events are excluded. Circles include combat. Blocked time estimates low displacement.
- DM1 recorded six circles near Y 980 and four ladder exits. DM5 actor 1 made three circles near Y 1024.
- DM3 pilot 095513 had 22 pickups and 12 circles. After changing drop approaches, 095946 had 21 and five. Actor 2 chose shaft stop 437 twice in 3038 ms. With longer routine supply routes and a stop cooldown, 100502 had 27 and nine. Actor 2 switched to bullets with 88 rounds left.
- With high-reserve retracing discouraged, DM3 had nine resupplies among 22 pickups. Five shaft exits, two aborts by actor 3. Actor 2 lost movement twice near (2188,976,1481). Pickup improvement remains inconclusive.
- All six runs passed spectator and waypoint reload checks. No new dumps in the archives. Restored opening videos in the isolated copy.
