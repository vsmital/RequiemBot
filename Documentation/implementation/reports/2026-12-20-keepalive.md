# DM1 keepalive and disposal, 2026-12-20

[Commands and replay checks](../../testing.md#stationary-lifecycle-tests)

| Private run | Observations |
|---|---|
| 20261220-202620-stationary | Five eight-byte frames delivered at 30013 through 150115 ms. Active pair sampled over 157531 ms. Test Quit at 160010 ms. Observer recorded empty roster at 211343 ms and absent session at 214937 ms. Main menu visible before PID stop. |
| 20261220-203053-stationary | Scoreboard contained both pointers. Stationary joined as Station* in first place above Player at zero each. Armed player model visible beside the hallway and pillar near the medkits. Host vector (2214.62,1004,1512.62), bot (2217.12,1004,1519.75). Shots produced no confirmed death or score change. |
| Same audit, Quit at 60017 ms | Stock destroy returned with remove=1 and object cleared. Deleting destructor returned with flags=1. Router retired, roster empty at 113125 ms, session absent at 118016 ms. No crash dump. |

Evidence covers active-player match close. The audit stops tracking the address after destructor return. It cannot certify heap integrity, transport release counts or independent mid-match removal.
