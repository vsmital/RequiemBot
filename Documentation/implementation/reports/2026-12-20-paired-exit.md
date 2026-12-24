# DM1 loopback and host Quit, 2026-12-20

`python tools/check-transitions.py out/runs/20261220-172121-transitions/requiembot.log paired-exit` passed. The stricter `roster` check failed as expected.

Host PID 11196, client PID 17060 at 127.0.0.1. Client archive `out/runs/20261220-172236-client/requiembot.log`. Times below use the host observer clock.

| ms | Observation |
|---|---|
| 50438 / 66985 | Solo spectator then playing |
| 207813 / 208047 | Second player appeared with object and state 3, then ready became 1 |
| 265563–573063 | Two unique entries, one local match, stable identities, local state 2 and other state 1 |
| 578125 | Roster empty, local cleared, session still present |
| 582688–615797 | Session absent, role still 1, all other baseline fields zero |

The user confirmed Quit returned to the main menu. Host match teardown passed before process exit (exit=1). No sampled return to solo play. The client runner stopped its process at the 450 s limit. The host still listed both players afterward. Neither independent removal nor a graceful client exit was observed.

Client role 0, local 3 to 2 at client time 194656 ms, other 1, both readiness fields zero. Both HUDs showed play. A waiting notice while the host was backgrounded and stale roster samples after client stop limit liveness conclusions. Identity tokens are observer-local.

## Test environment

`tools/compare-d3d.py` compared the installed build with local GOG and patch backups. Four backups matched the GOG hash database. Original 1.bak SHA-256 `f472aa5f1ebf5a2b40346b6a530f9a97d2bce72fb1865fb3fd1b4be7fa990b76`. Installed SHA-256 `18db8cae2e2c3975175fb0e36f253b67d9354bae21b08634deeb1276bccbc0e6`. Identical .text, .data and .rdata. Differences in two version resources and five header bytes.

After the [quarantine](2026-12-20-loopback.md), Defender definitions changed from 1.467.78.0 to 1.467.93.0. Client executable and both test folder scans completed without a repeat detection. False positive suspected, unconfirmed. User authorized the isolated host copy and loopback run with protection enabled. The quarantined vendor snapshot was left alone.

## Offline bot

x86 stationary test passed with simulated admission, synchronization, play, 1500 neutral frames, death, respawn and release. Separate cases covered partial rollback, rejected play, changed map and substituted token. No live bot or network peer in the simulation. All 28 observer replay cases passed.
