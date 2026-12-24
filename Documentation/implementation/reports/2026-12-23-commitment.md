# Route commitment and pickup conflicts, 2026-12-23

`python tools/check-navigation.py out/runs/20261223-164612-stationary 120000`

[Four bots and local spectator](../../testing.md#private-spectator-navigation-on-dm1-through-dm7). Compare the first 120 seconds with [prior runs](2026-12-23-basin.md). Spawns varied and learned caches grew. Node counts use archived files, including later saves. Return includes intentional reversals.

| Map | Run | Nodes loaded to saved | Pickups | Encounters | Shots | Return | Stalls | Possible circles |
|---|---|---|---:|---:|---:|---:|---:|---:|
| DM2 previous | 161748 | 661 to 683 | 61 | 22 | 353 | 4.62% | 2 | 11 |
| DM2 pilot | 164138 | 683 to 705 | 48 | 13 | 217 | 5.07% | 1 | 13 |
| DM2 final | 164612 | 705 to 722 | 68 | 22 | 382 | 3.03% | 2 | 5 |
| DM6 previous | 162429 | 1274 to 1289 | 29 | 11 | 160 | 3.25% | 1 | 6 |
| DM6 pilot | 164904 | 1289 to 1306 | 33 | 11 | 106 | 2.50% | 2 | 7 |
| DM6 final | 165245 | 1306 to 1326 | 24 | 15 | 154 | 2.72% | 1 | 4 |
| DM7 previous | 163150 | 547 to 597 | 78 | 36 | 526 | 4.18% | 1 | 5 |
| DM7 final | 165547 | 597 to 636 | 88 | 37 | 428 | 1.03% | 0 | 4 |

- DM2 pilot held against X 2108 at 170 s. After moving the approach east, actors 3 and 1 crossed from Z 1531 to below 1510 in 1068 ms each. Stalls at (2063,939,1429) and (2042,944,1470). Post-pickup return fell from 2.29% to 0.34%.
- DM6 pilot stalled after reaching X 2128. With an extra turn toward Z 2089, actor 2 reached X 2120 at 43946 ms. Actor 3 stalled upstairs near (1979,1056,1966) on approach to 508, then reached Z 1979 within 782 ms. The final change after DM2 affected DM6 only.
- DM7 actor 3 crossed Z 1624 upstairs at 6326 ms and reached Y 1024 at 8261 ms. No goal for 468 or forced deck release observed. Western landing at 51738 ms and eastern landings at 63050 and 113967 ms.
- Screening loop goals for another bot starting the same target within 900 ms gave 1 to 0 on DM2, 7 to 0 on DM6 and 1 to 1 on DM7. Same-bot switches within 1250 ms fell from 5 to 2, 3 to 0 and 2 to 0 respectively. Clear the last goal on lost, defer or collected. These counts can include interruptions. On DM7 actor 2 diverted at 67520 ms before actor 4 selected 441 at 67711 ms.
- All five local matches passed spectator and archived waypoint reload checks with four joins and moving fire. No dumps archived. Hosts stopped by PID. Restored isolated movies and verified preset hashes.
