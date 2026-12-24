# Second local player, 2026-12-20

`build\local-pair.exe` exited 0 on the system x86 DirectPlay TCP/IP provider. One interface, no remote peer. Final run used control 3178371 and second 3178368. IDs varied across runs.

| Observation | Result |
|---|---|
| Registration | One type 3 event to control, second ID as subject, kind 1, flags 8 (local). Event count 1, session descriptor count 2. An earlier assertion on event count failed and was replaced by the descriptor check. |
| Shared queue | ALL returned control to second and second to control with correct IDs. |
| Filtered queue | TOPLAYER retrieved the later control-bound token first, then the pending second-bound challenge and matching return token. |
| Cleanup | One type 5 event for second delivered to control. Descriptor count 1. Control remained local, removed ID query failed. Control destruction and Close succeeded. |

The probe used test DWORDs. No Requiem Tick0, map placement, inactivity interval or game object disposal was exercised. The [stock receive path](../../engine/lifecycle.md#second-local-registration) prevents a safe unmodified launch with two local players. No game launch or injection.
