# Player control and respawn

D3D static candidates. See [instruction evidence](symbols.md#control-and-combat) and [session ownership](lifecycle.md).

## Can an additional player run without a peer?

**Stationary Play verified in private DM1.** The host simulates player objects locally. Its own input travels through one in-process queue tied to the selected local player. A second local DirectPlay sender delivered acknowledgment and Play independently. Continuous movement remains unverified.

| Stage | Evidence | Consequence for a second player |
|---|---|---|
| Input ownership | `route_actions` and `process_actions` use one queued length and one local pointer. `receive_actions` looks up other senders by ID. | Sharing the host queue would target the human. |
| Admission | `join_state` initializes state 3. Host initial placement skips nonlocal players in that state. Regular update packing also skips them. | A populated roster and an allocated object can still be inactive. |
| Map synchronization | `tick_distribution` delivers Tick0 locally for the selected player and uses a network send for others. A matching `tick_response` establishes readiness. | Unanswered synchronization can trigger removal after the retry count exceeds 20. Map transitions clear readiness. |
| Continued presence | `host_expiry` checks the age of nonlocal activity when enabled. `client_roster_check` separately removes stale entries on clients. | Movement alone does not demonstrate persistence or visibility to other clients. |
| Simulation | `host_objects` walks an object list. `player_step` reads each object's command state. | Once admitted, the object's movement and respawn branches have no direct receive requirement in the inspected code. |

## Movement

`sample_actions` accumulates local actions until `pack_actions` consumes them. The host processes queued and received actions in the same routine. The type 5 branch updates the selected object's previous, current and accumulated inputs. Separate values feed orientation. The host runs a control pass before a movement pass.

| Candidate live input | Mask | Evidence |
|---|---|---|
| Forward / backward | 0x1 / 0x2 | Opposing changes to two floating-point fields in `live_actions` |
| Move left / right | 0x10 / 0x20 | Input indices 2 and 3 in `sample_actions` |
| Rotate left / right | 0x4 / 0x8 | Indices 6 and 7, modified by Strafe (0x2000) |
| Jump / crouch | 0x400 / 0x800 | Indices 4 and 5 |
| Run | 0x1000 | Index 11, conditional inversion |
| Fire | 0x40 | Index 14, gated by additional checks |

These are action masks inferred from the UI index table and sampler. Mask 1 produced 22.62 horizontal units of displacement in 1018 ms in one DM1 trial. [DM1 steering](../implementation/reports/2026-12-20-navigation.md) confirmed masks 1, 2, 16 and 32. Horizontal forward projects along (sin yaw, cos yaw) in XZ with yaw in degrees. Sustained speed remains unverified.

## Combat respawn

1. `damage` checks host authority, reduces health and enters the death routine at zero. That routine sets the dead flag.
2. While dead, either Jump or Fire can set the same 0x400 request. `respawn_test` tests that bit instead of running the live movement branch.
3. The request calls `start_position` with the associated player and automatic selection. It then calls `reset_after_death`, which clears the dead flag and writes health 100.
4. The client also has conditional death and reset calls. Map-object construction is a separate path. [Live DM1](../implementation/reports/2026-12-20-life.md) confirmed recovery 65 ms after the request. The two-second wait is a bot policy. Engine protection duration remains unknown.

## Peerless synchronization

The resolver initializes the activity timestamp. Receive updates it before checking the Tick0 value. A matching value sets readiness and clears retries. Activity age, acknowledgment and placement therefore measure different things. A fresh timestamp alone cannot demonstrate synchronization. The 120000 comparison also depends on the host enable flag and a nonzero timestamp. See [observe_activity and observe_retry](symbols.md).

### Tick0 fields

[Instruction evidence](symbols.md) and [DM1 observation](../implementation/reports/2026-12-20-tick0.md). DWORDs are little endian.

| Direction | Layout |
|---|---|
| Host prefix | Zero DWORD, byte 11, token DWORD, mode byte, byte length, path bytes. A second length-prefixed string, settings, groups, object block and terminated ID list follow. The [live DM1 run](../implementation/reports/2026-12-20-stationary.md) consumed all 60 bytes. |
| Client reply | Sequence DWORD, 0xfffffffe DWORD, token DWORD, byte length, path bytes. |

The host compares the token after skipping the path. The probe additionally compares the exact path and expected sequence. The probe has no map loader or game-side acceptance signal. A consumed local buffer may retain the header briefly.
The [DM1 test](../implementation/reports/2026-12-20-keepalive.md) confirmed activity refresh with sequence and zero alone. Candidate action 5 carries the respawn bit alongside orientation and selection data. A nonzero game+0x238 masks it out. A blank selection payload could change equipment. See remote_respawn_input in [symbols](symbols.md).

## Health pickups

The simulation list exposes placed items across rooms. DM1 has 12 type 11 and three type 4 health items in the initial [trial](../implementation/reports/2026-12-20-pickups.md). The host applies the pickup on contact and allows health above 100. See simulation_items, room_items and health_pickup in [symbols](symbols.md).

## Equipment

The nonlocal inventory differs from the human inventory. See bot_inventory and equipment_contact in [symbols](symbols.md). Weapon contact can leave the weapon active. Check acquisition by its specific ownership bit. Ammo uses a capped WORD per slot. Armor upgrades use the player object directly.
