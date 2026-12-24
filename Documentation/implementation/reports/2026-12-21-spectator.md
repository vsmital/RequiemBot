# DM1 spectator weapon presentation

`python tools/check-spectator.py out/runs/20261221-104338-stationary`

`Get-FileHash vendor/dm-test/Models/MCrun.ani,vendor/dm-test/Models/MCRunFire.ani`

Four bots, spectator state 3 throughout, no spectator target. Final bot scores 8, 6, 3, 9. Session cleared before exit. The isolated D3D.exe matched the documented build hash.

| Weapon | Shots | Equipped pose samples | Player model |
|---|---:|---:|---|
| Pistol | 397 | 10017 | 10 |
| Rifle | 259 | 2386 | 10 |
| SSM | 10 | 753 | 10 |

Stationary equipped rifle at 162394 ms, SSM at 165389 and rifle at 168034. The player saw one gun held low. The model index alone cannot exclude separately rendered attachments. D3D.exe 0xa8510 binds appearance independently of inventory selection at 0xaa170.

## Pose selection

Among 1625 living bot samples within 200 ms after the most recent shot, 149 used moving fire, 13 standing attack, 67 walk and 3 idle. The remaining 1393 used three unidentified clips. Sampling at roughly 50 ms intervals cannot count every short transition. See [selector evidence](../../engine/symbols.md).

Candidate damage clips account for 1351, 36 and 6 of those samples. Their pointer spacings 7960 and 30888 match RSDam1.ani plus 20 bytes, then RSDam2.ani, RSDead1.ani and RSDead2.ani plus 20 bytes each in models3.txt order. The original trace lacked direct comparisons with damage slots. Repeated hits reset phase at 0xa9755/71. The damage branch outranks attack while alive.

Model 10 uses RSWalk for walk, RSatt1 for standing attack and MCRunFire for moving fire. MCrun and MCRunFire are identical (SHA-256 c3523918797636b2f31481f7e9f0cbb421d0ba1b741bbb5f2b29763c079e05b2). RSWalk is distinct. A move from walk to moving fire can still change arm position. Identical run files supply no additional recoil.

## Offline asset hypotheses

MC.mdl appears to have 18 records of 56 bytes starting at file offset 55. Vertex counts at record +32 lead to a 30-vertex elongated part at offset 4471, index 13, after the hand. Its local Y spans -1.79 to 0.48. The other arm has no matching part. This suggests an integrated gun. No verified per-weapon model selector was found.

Candidate animation tracks start at file offset 56 with rotation and translation, then 17 more joint rotations. Track 13 follows the hand by roughly 0.438 units. Evaluating cubic quaternion coefficients at phase 10 and composing tracks 0,7-13 gives estimated forward components along local negative Y of 0.51 for RSWalk, 0.99 for MCRunFire and 1.00 for RSatt1. These estimates support a native pose trial. They are not confirmed renderer transforms or runtime layouts.

The diagnostic build now labels damage and jump clips and records reaction and inventory flags. No animation, mesh or attack behavior changed during this investigation.
