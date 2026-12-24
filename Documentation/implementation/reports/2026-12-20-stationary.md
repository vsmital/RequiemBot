# First stationary DM1 player, 2026-12-20

`tools\run-host.ps1 -Scenario stationary -Seconds 300`

| Run under out/runs | Result |
|---|---|
| 20261220-200641-stationary | Stock server player denied the second local ID. Standalone server probe reproduced 0x8877000a. |
| 20261220-201034-stationary | Private peer session, joins disabled. Without the receive event the second player stayed in state 3 for 20 retries. At 230937 ms the host retained its address and continued with one active human. |
| 20261220-201512-stationary | Shared the stock event. The main thread delivered all 60 bytes of DM1 Tick0 to the bot. Empty object block, four ID bytes. Stock dispatch accepted the 25-byte acknowledgment and 9-byte Play. |

The human remained selected in state 2. At 153547 ms the new member was in state 3. By 153656 ms it had state 1, readiness, an object and zero retries. No movement was sent. The menu showed the human in second place. Visual identification of the bot and final object destruction were not established.

Replay with `python tools/check-stationary.py out/runs/20261220-201512-stationary`. The additional paired-roster guard was added after this capture.
At 273719 ms (120063 ms after the first active sample), Requiem removed the idle bot from play and retained its address. The human remained active. Automated Quit did not take effect. Runner shutdown cannot establish graceful teardown.
