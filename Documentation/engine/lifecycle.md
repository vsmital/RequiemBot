# Multiplayer lifecycle

D3D only. All interpretations are candidates. Labels refer to the [instruction evidence](symbols.md#hosting-and-players).

## What indicates a hosted match?

| Observation | Interpretation | Limitation |
|---|---|---|
| `launch_choice` | Host and connect use different menu branches. | The host choice precedes session creation. |
| `create_session` | On success the game stores a session and sets two flags. | `session_state` can be set early. A separate global is written even on failure. |
| `host_role` | A nonzero value selects host work, including the roster loop. | The lobby can supply 2. Equality with 1 would miss that path. |
| `map_transition` | A nonzero value enables per-player map setup. Zero takes a cleanup path. | The lifetime of this value during loading and exit is unverified. |
| `mode_set` | The preset's first integer selects a mode. Values 1–4 pass through, others map to 0. | Zero is also the initial value. Mode alone cannot establish multiplayer. |

The UI loads DeathMatch and Team-DM labels for controls with values 0 and 1 and a shared callback. The proposed mapping is 0 for DeathMatch and 1 for Team-DM. The complete callback-to-preset path remains unverified. DM7.mpc selects 1 while DMALL.mpc selects 0 and includes DM7. A map name cannot establish mode.

The [DM1 observation](../implementation/reports/2026-12-20-dm1.md) captured a transient host flag before session creation. Spectator mode had a local pointer and roster count of one. Neither observation establishes active participation. No combination is approved for bot activation.

## Player lifetime

1. **Local player.** The game checks the session's local pointer. A missing player takes the create, add and local-selection path. Repeating this path risks replacing the human player's local selection.
2. **Network player.** The system-create and verification paths resolve an ID and add a pointer. The roster rejects duplicate pointers and stops appending at 16. The configured session limit can be lower.
3. **Map object.** The player-added callback conditionally runs map setup. A host loop also visits existing players. Map setup reuses an associated object or allocates one. See [combat respawn](control.md#combat-respawn) for the separate death path.
4. **Disconnect.** The system-destroy path looks up the ID. The session removes the active pointer, calls player cleanup with deletion disabled and moves the entry to the old list. The Tick0 timeout path can reach the same session operation.
5. **Session close.** Cleanup visits active and retained players with deletion enabled. The game clears the session pointer. Roster removal alone does not establish final destruction.

## Stationary player admission

The [DM1 transition](../implementation/reports/2026-12-20-transitions.md) distinguishes playing from spectating even with readiness and object presence unchanged. The candidate Play and Fire paths converge on a request. The placement branch assigns different values to local and other players. Copying the human's state would skip placement.

Reusing local creation risks changing both the selected player and a shared ID. The system-create path resolves an ID, adds the result and invokes the player-added callback. An existing ID can return the human's player. A distinct identity must survive local selection checks, placement, [synchronization and expiry](control.md) and cleanup even with zero movement. No peerless identity source or callable ABI is confirmed.

Quit can reach session close twice through the game table. The null check protects the second session call. Map cleanup alone cannot establish session destruction. See [symbols](symbols.md) for the branch evidence.

The candidate add path can reach the local ID comparison even when the roster is full. A skipped append therefore gives no assurance that selection stayed unchanged. The [solo observation](../implementation/reports/2026-12-20-roster.md) establishes the baseline for checking selection.

The [paired run](../implementation/reports/2026-12-20-paired-exit.md) shows that host role alone survives Quit. Readiness also differs across observers. The candidate host join resets readiness after adding a spectator. The client verification branch skips hosts.

Roster unlink and disposal are separate. The candidate retention path assumes an attached map object and can keep removed players until eviction or session close. A partially constructed player cannot safely use that path. See [symbols](symbols.md).

### Peerless identity and disposal

Both observed local creation callers explicitly select the result. The inner local lookup can query the transport for a name and append before the later bounded add. The descriptor resolver avoids that name lookup on a miss, but its ID reaches transport sends and potentially final disposal. The all-ones value skips the disposal call and also appears in local selection initialization. Neither route establishes a safe synthetic ID.

A [private DM1 host](../implementation/reports/2026-12-20-stationary.md) admitted a second local ID through DirectPlay with the human still selected. Stock client/server hosting denied the second ID. Exactly-once disposal remains unverified. See [local_append and identity_disposal](symbols.md).

### Second local registration

The [standalone test](../implementation/reports/2026-12-20-local-pair.md) establishes two local DirectPlay players on one interface. Requiem's candidate system handlers can add and destroy a roster member from notifications alone. Direct insertion as well as notification processing risks duplicate initialization. Direct transport destruction followed by notification cleanup and eventual retained-player disposal risks a repeated destroy request.

The candidate receive loop peeks and consumes all destinations. Host dispatch uses the sender for roster lookup and ignores the destination. A host update addressed to a second local ID can reach the human's input parser. An independent filtered reader would race the stock consumer. See [receive_all and recipient_dispatch](symbols.md).
