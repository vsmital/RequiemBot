# D3D transitions, 2026-12-20

[Procedure](../../testing.md) · [Build](../../engine/binary.md) · Isolated copy, external observer, bots disabled.

| Run under out/runs | Observation | Result |
|---|---|---|
| 20261220-123108-transitions, PID 12948 | LAN DM1 spectator at 66203 ms. Escape then Fire. Weapon and scoreboard visible, player 2 from 279891 ms through 499109 ms. Player was 3 before joining. Both phases had ready=1 object=1 count=1 local=1. | Play passed |
| Same run | Quit selection did not respond to automated keys. Closed by PID. No subsequent menu sample. | Live teardown unverified, checker rejected forced exit |
| 20261220-123944-single, PID 8168 | New Game, Purgatory, Into the Darkness. HUD visible. All observed fields zero including 164562–180906 ms. Closed by PID. | Single passed with `--hud-ms 164562` |

The isolated campaign run tests the observer's exclusion criteria. No active bot code ran. [Static checks](../../../tools/check-lifecycle.py) cover Quit dispatch and session clearing separately.
