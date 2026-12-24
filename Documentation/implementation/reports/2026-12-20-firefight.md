# Private DM1 combat movement

`python tools/check-firefight.py out/runs/20261220-220221-stationary`

| Run | Evidence |
|---|---|
| 215658 | South ramp route started at 32.599 s with 28 points. Reached Y 1004 by 44 s. Player moved after two minutes. No sight or shots in 240 seconds. Session closed cleanly. |
| 220221 | First sight at 1.820 s, range 7.71. Backed away, then used both strafe directions. Player dead at 5.932 s. Score 1–0, ammo 100 to 87. South and west climbs started at 56.653 and 72.839 s. Reached the western hall at Y 1024 by 85.198 s. |

Different spawn pairs prevent a direct frequency comparison. The close start in the second run does not establish a faster search. The replay measures lateral displacement relative to the preceding aim direction. Player displacement during hits may include knockback.

`build\stationary-test.exe` checks obstacle rejection, retreat, closing distance, changing the dodge direction after armor loss, stalled pursuit, memory expiry and ramp selection. `python tools/test-firefight.py` checks synthetic replay acceptance and rejection.

Both audits passed. The second replay counted 21 lateral intervals and 13 damaging shots. No return damage, active target motion, pursuit or damage-triggered evasion was recorded. Player remained down until Quit. Both firefight checks correctly reported incomplete.

## Human playtest 221444

`python tools/check-firefight.py out/runs/20261220-221444-stationary`

Station* beat Player 2–1 in 240 seconds. First sight at 7.488 s. Player killed Station* at 87.077 s and the bot returned at 89.169 s. Quit detached and destroyed the bot, then the session and roster cleared.

| Behavior | Evidence |
|---|---|
| Pursuit | 71 samples. Grouping by sight loss and life, 14 of 19 pursuits closed more than 3 horizontal units toward the last visible sample. At 37.947 s the distance went from 39.5 to 19.1. |
| Return fire | 153 shots and 15 incoming damage samples. At 16.479 s bot HP fell from 100 to 92 while a return shot reduced Player HP from 218 to 216. |
| Evasion | Strafe mask switched from 16 to 32 on that hit. Replay measured 162 lateral intervals including 36 evasive intervals. Avoided hits cannot be measured from these logs. |

Two earlier starts reported callback error 87. The launcher now retries that error for up to five seconds on the same live thread. Registration succeeded on 221444. The underlying cause remains open.
