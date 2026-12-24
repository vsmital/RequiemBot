# DM1 steering and roaming, 2026-12-20

[Replay](../../testing.md#dm1-navigation) for 20261220-204555-stationary. Private two-player host, no remote peer.

| Command | Horizontal displacement in map units |
|---|---:|
| Forward | 15.80 |
| Backward | 22.97 |
| Left | 23.24 |
| Right | 22.12 |
| Forward after yaw 311.999 to 41.999 | 20.92 |

During 45 seconds of roaming the sampled XZ segments totaled 581.42 units. Eight stalls triggered reverse, sidestep and redirection. Seven had at least two units of displacement on the next advance sample. The final redirect at 54598 ms preceded the stop at 55027 ms by less than one sampling window. Sliding counts as displacement. This measures local recovery, not arrival at a destination.

Quit at 60017 ms. Object detached, destructor returned and router retired. Session absent at observer time 112046 ms. No crash dump.
