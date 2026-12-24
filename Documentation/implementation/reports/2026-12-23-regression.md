# Seven-map navigation regression, 2026-12-23

`python tools/check-navigation.py out/runs/20261223-185741-stationary 120000`

[Local spectator with four bots](../../testing.md#private-spectator-navigation-on-dm1-through-dm7). One 120 s sample per map on the same build. Compare previous to current using [DM1/3/5](2026-12-22-retreats.md), [DM2/6/7](2026-12-23-commitment.md) and [DM4](2026-12-23-climbs.md). Spawns varied and waypoint caches evolved. Returns include intentional reversals. Nodes show loaded and archived counts.

| Map | Previous run | Run | Nodes | Pickups | Stalls | Return | Encounters | Shots | Possible circles |
|---|---|---|---|---|---|---|---:|---:|---:|
| DM1 | 221243 | 190351 | 1710 to 1716 | 31 to 38 | 0 to 1 | 0.25% to 1.64% | 17 | 370 | 3 |
| DM2 | 164612 | 190042 | 750 to 763 | 68 to 56 | 2 to 1 | 3.03% to 4.01% | 24 | 396 | 8 |
| DM3 | 221543 | 190641 | 1764 to 1772 | 30 to 34 | 0 to 0 | 1.27% to 2.09% | 21 | 314 | 5 |
| DM4 | 145557 | 190933 | 504 to 534 | 41 to 46 | 1 to 0 | 2.04% to 5.50% | 28 | 317 | 4 |
| DM5 | 222736 | 191229 | 2048 to 2048 | 54 to 50 | 1 to 1 | 1.75% to 0.92% | 12 | 312 | 3 |
| DM6 | 165245 | 185741 | 1340 to 1355 | 24 to 34 | 1 to 3 | 2.72% to 4.10% | 13 | 137 | 6 |
| DM7 | 165547 | 191524 | 636 to 650 | 88 to 82 | 0 to 1 | 1.03% to 0.54% | 51 | 444 | 3 |

- DM2 pilots 184408 and 184813 each had two stalls. Actor 1 climbed from Y 938 to 944 in the first. Actor 4 cleared the descent turn in the second. Final run had three ladder landings and no logged step guidance. One stall at (2075,988,1494), 818 ms to move 10 units.
- DM6 pilot 185217 stalled approaching 508 from the east at (1979,1056,1966), on the crossing at (2142,1012,2074) and after choosing 508 from 47.5 units below. Final run cleared the upper turn at 10767 to 11835 ms. Post-pickup returns fell from 2.14% to 0.67%. Stalls at (2040,1012,2157), (2011,1012,1765) and (2005,1022,2054) took 1066, 434 and 567 ms to move 10 units respectively.
- DM1, DM5 and DM7 took 434, 331 and 466 ms respectively to move 10 units after a stall, using full precision logged positions. DM3 had four ladder landings in the first minute. DM4 spent 9.28 s of about 17.5 s of returns at rounded Y 1016. DM7 actor 3 crossed the deck from Z 1578 to 1624 in 2.6 s.
- All seven spectator checks and archived waypoint reloads passed with four joins and moving fire. No dumps archived. Hosts stopped by PID. Restored isolated movies and verified preset hashes.
