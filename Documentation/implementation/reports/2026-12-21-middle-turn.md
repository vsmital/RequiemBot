# DM1 middle-floor turn and route selection

`python tools/check-navigation.py out/runs/20261221-153215-stationary 300000`

Four bots, local spectator, first five minutes per run.

| Run | Rapid goal repeats | Middle crossings | Corner blocks | Circles | Blocked seconds | Pickups |
|---|---:|---:|---:|---:|---:|---:|
| 151037 baseline | 16 | 12 | 2 | 10 | 1.76 | 55 |
| 153215 retained | 4 | 11 | 0 | 17 | 1.40 | 57 |
| 153915 discarded | 1 | 12 | 0 | 18 | 4.66 | 46 |

Rapid repeats count consecutive identical loop goals per bot less than 1.5 s apart. Crossings span z=1546 to 1552 in either direction within 1.5 s at x=2215–2236 and y=1004. Corner blocks use the movement checker within six units of (2222,1004,1545).

The retained build preserves routes on unsuccessful resupply searches. Steering away from a projected crossing for one second increased blocked time in the second trial. Neither trial reduced overall circles.
