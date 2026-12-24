# Pickup routes and encounters, 2026-12-23

`python tools/check-navigation.py out/runs/20261223-151055-stationary 120000`

[Four local bots, spectator host](../../testing.md#private-spectator-navigation-on-dm1-through-dm7). Compare the first 120 seconds with [learned DM2 and DM6 runs](2026-12-23-climbs.md) and [empty-cache DM7](2026-12-23-maps.md). The last save can fall outside the sample. Spawns varied and each match extended the previous cache. Sight samples estimate encounters. Return includes intentional reversals.

| Map | Run | Nodes loaded to saved | Pickups | Encounters | Shots | Longest quiet (s) | Return | Stalls | Possible circles |
|---|---|---|---:|---:|---:|---:|---:|---:|---:|
| DM6 previous | 145011 | 879 to 978 | 18 | 7 | 69 | 33.5 | 4.31% | 1 | 6 |
| DM6 central lane | 150310 | 978 to 1025 | 32 | 18 | 173 | 22.1 | 1.81% | 5 | 3 |
| DM6 upper recovery | 150701 | 1025 to 1081 | 22 | 12 | 175 | 32.0 | 3.05% | 4 | 7 |
| DM6 final | 151055 | 1081 to 1131 | 32 | 18 | 253 | 16.3 | 2.95% | 4 | 4 |
| DM2 previous | 145302 | 480 to 540 | 32 | 28 | 405 | 22.4 | 5.19% | 1 | 9 |
| DM2 pilot | 151355 | 540 to 613 | 59 | 22 | 306 | 28.6 | 7.27% | 5 | 11 |
| DM2 final | 151757 | 613 to 633 | 55 | 18 | 358 | 6.7 | 5.54% | 1 | 9 |
| DM7 previous | 132221 | 0 to 329 | 94 | 42 | 483 | 7.3 | 0.63% | 0 | 3 |
| DM7 learned | 152058 | 329 to 421 | 87 | 40 | 473 | 6.0 | 1.76% | 1 | 2 |

- In 150310 actor 3 stalled four times near X 1945 on the upper floor. The next build limited the time spent pushing into the platform. In 150701 three bots stalled at X 2155 on the lower floor. Recorded crossings in 145011 and 150701 informed the east lane adjustment.
- In 151055 actor 1 reached X 1981 Z 2004 via the upper exit. The east adjustment activated without a stall there. Two stalls occurred at (2067,1038,2082). All ten follow-up pickups succeeded. All three DM6 runs exceeded the previous pickup and encounter counts but also had more stalls.
- In 151355 actor 2 collected kits 425 and 426 then stalled twice. Successful turns at 23 and 73 seconds provided the approach for a DM2-only change after the final DM6 run.
- In 151757 actor 1 cleared the kit corner at 75 seconds then doubled back for armor 428 and collected it at 78295 ms. Post-pickup return rose from 3.96% to 5.12%. Combat collections rose from 6 in 25 starts to 20 in 30. Both ladders worked in 151355 and three upper landings occurred in 151757.
- DM7 had one stall at (1975,1040,1572.5) and 18 successful follow-ups. All 421 nodes were connected ignoring direction. The JAM scan found no standard rung group despite the ladder-like structure visible at spawn. Vertical access remains unconfirmed.
- Each match verified local hosting and four joins. All bots moved and fired. Spectator checks and archived waypoint reloads passed. No dumps archived. The runner stopped each host by PID. Restored isolated movies and verified preset hashes.
