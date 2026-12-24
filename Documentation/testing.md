# Offline checks

~~~powershell
python tools/vendor.py
python tools/check-snapshot.py
python tools/check-lifecycle.py
$b = "vendor/$(Get-Content vendor/current)"
foreach ($m in 'D3D.exe','3DFX.exe','Requiem.exe') {
    python tools/peinfo.py "$b/bin/$m"
    python tools/xref.py "$b/bin/$m" -s '(?i)dm\*|\.mpc'
}
python tools/disasm.py "$b/bin/D3D.exe" 0xd33bd 0xd600e -n 5
python tools/disasm.py "$b/bin/3DFX.exe" 0xd3e1d 0xd68ae -n 5
python tools/xref.py "$b/bin/D3D.exe" -s 'NetSession|OnSys|NetRequiemPlayer|VerifyPlayer|Tick0'
python tools/disasm.py "$b/bin/D3D.exe" 0x8feb0 0x8e2a0 0x95850 0x93ee0
python tools/check-docs.py
~~~

Python 3.12. Snapshot input defaults to the installed game directory. Pass another install as a positional argument. Output stays under `vendor/`. The checker verifies snapshot integrity and matches presets to the saved archive inventory.

Byte-scan hits can point inside operands. Verify instruction boundaries before recording RVAs. Disassembly uses Capstone when available or MSVC dumpbin with preferred VA operands. Ghidra requires an existing `$b/ghidra/requiem.gpr` and runs read-only.

The lifecycle check verifies the documented D3D hash, menu and control labels, direct calls, table slots and selected instructions. It prints preset switch results. These static checks cannot establish runtime behavior.

~~~powershell
python tools/disasm.py "$b/bin/D3D.exe" 0xaa250 0x97722 0xaa830 0xa9700 0xabc90 -n 60
python tools/disasm.py "$b/bin/D3D.exe" 0x974a0 0x97c0e 0x95124 0x9736a -n 40
~~~

## Runtime

Extended scenario, same build and LAN restrictions. Run `tools\run-host.ps1 -Scenario transitions -Seconds 600`. Observe DM1 spectator, join play, leave through the game menu and start a fresh single-player game in the isolated copy. Compare player, ready and object presence with HUD observations. Allow at least 10 seconds per stable phase. If leaving ends the process, use `tools\run-host.ps1 -Scenario single -Seconds 300` for the campaign check. Do not overwrite saves.

~~~powershell
# Once, with vendor/dm-test absent
Copy-Item -LiteralPath 'D:/games/Requiem - Avenging Angel' -Destination vendor/dm-test -Recurse
tools\build.cmd
build\requiembot-launch.exe --check
tools\run-host.ps1 -Seconds 300
python tools/check-host.py out/runs/<run>/requiembot.log
~~~

Follow [project rules](../AGENTS.md) and the [game runner](../.agents/skills/game-runner/SKILL.md). Use MSVC x86 RelWithDebInfo. Observe menu, then host DM1 on LAN or loopback only. No browser, registration or bots. Require visible gameplay and a stable session, host role, map flag, one player and local pointer for 10 seconds. Record raw values every change or five seconds. Create an empty file named `stop` in the current run directory to finish early. The script closes the matching child by PID and archives the run log.

~~~powershell
python tools/check-transitions.py out/runs/<run>/requiembot.log play
python tools/check-transitions.py out/runs/<run>/requiembot.log teardown
python tools/check-transitions.py out/runs/<single-run>/requiembot.log single --hud-ms <first-observed-gameplay-ms>
~~~

Close the spectator menu with Escape and click Fire once. Confirm weapon and scoreboard. For teardown select Quit and observe the menu for at least 15 seconds before stopping. Quit may leave role=1 with all other baseline fields zero. Fresh single-player still requires role=0. For single use a fresh process and record the log time when the campaign HUD is visible. Menu samples alone cannot distinguish campaign gameplay.

## Roster

~~~powershell
python tools/test-transitions.py
python tools/check-transitions.py out/runs/<run>/requiembot.log roster
~~~

Use the transitions scenario with the current observer. Hold solo spectator and solo play for 15 seconds each. Have one LAN player join for at least 135 seconds, then leave. Keep playing solo for 15 seconds. Confirm the second player visually and check the host controls separately.

The observer counts local pointer matches and compares all roster IDs for uniqueness. The run-local identity number changes when the sampled session pointer, local pointer or local ID changes, or after loss of selection. No addresses or player IDs are logged. The roster check requires 125 seconds with two entries, one unchanged local identity and distinct IDs, then solo play. Sampling cannot rule out changes between reads or replacement of the other player. Older play logs lack identity evidence.

## Offline controller and match replay

~~~powershell
tools\build.cmd
build\stationary-test.exe
python tools/test-transitions.py
python tools/check-transitions.py out/runs/<host-run>/requiembot.log match
~~~

The offline test uses logical handles. No game files are required. The match replay requires solo spectator, solo play, two distinct roster entries with the same second identity, readiness and object presence for 125 seconds, solo play again and a stable empty baseline. Confirm participation and return to menu visually. Both match and paired-exit require host-side otherState=1. Use paired-exit for direct teardown from two players. It cannot verify independent departure.

See the [isolated loopback run](implementation/reports/2026-12-20-paired-exit.md). The optional client scenario uses vendor/dm-client and a separate client.log under the same local log directory. Both runs archive as requiembot.log in separate run directories. Identity numbers are scoped to one observer.

## Admission diagnostics

~~~powershell
python tools/check-lifecycle.py --image vendor/dm-test/D3D.exe
build\observe-test.exe
~~~

The image override retains the SHA-256 check. The observer test uses synthetic memory. Session samples include selectorMatch (comparison with the local ID), retained (bounded list size) and priorRetained (previous sample's second player address in that list). No old object is read. Address reuse is possible. Paired samples also include retries and activity (unset, within or over the raw threshold). These fields are diagnostic. The transition checker accepts earlier traces and validates the new format when present.

## Standalone DirectPlay pair

~~~powershell
tools\build.cmd
build\local-pair.exe
~~~

The x86 build uses the bundled DirectPlay declarations. Run manually with LAN allowed. Uses the system TCP/IP provider, unique application ID, private random-password session and two local players. No game, discovery or remote connection needed. Expect `recipient filtering passed`, session population 2 then 1 and `local pair passed`. Test tokens exercise delivery only.

## Tick0

Run `build\local-pair-test.exe` offline and `build\local-pair.exe` under the standalone LAN conditions above. The latter also sends a synthetic DM1 frame, deliberately changes the first reply token and retries immediately.

The passive solo host observer reports tickPrefix. Queued means the DM1 prefix and source token matched with a nonzero length. Residual means length zero with matching prefix, source and parsed tokens. Absent includes overwritten buffers. Unknown means a failed or inconsistent read. No packet bytes or token values are logged.

## Experimental stationary DM1

~~~powershell
tools\build.cmd
build\local-pair-test.exe
build\local-pair.exe --server
tools\run-host.ps1 -Scenario stationary -Seconds 300
~~~

The server control passes on the expected second-player denial. The stationary scenario uses the isolated copy and its own x86 DLL. All hosted games in that process use private peer mode with joining disabled. Only start DM1 with TCP/IP and LAN bandwidth. Press Fire to enter play. Check dm1-bot.log and requiembot.log together. Quit through the game menu and wait for session zero before stopping. No client or online browser. The bots=1 header means a requested attempt.
## Stationary lifecycle tests

~~~powershell
tools\run-host.ps1 -Scenario stationary -TestQuit -Seconds 420
python tools/check-stationary.py out/runs/20261220-202620-stationary --keepalive
tools\run-host.ps1 -Scenario stationary -Audit -Seconds 240
python tools/check-stationary.py out/runs/20261220-203053-stationary --audit
~~~

Use the new run directory on replay. TestQuit sets the stock Quit reason after 160 seconds of bot play. Audit displays the stock scoreboard, samples spawn vectors, observes cleanup and requests Quit after 60 seconds. Both require the isolated DM1 procedure above. The default stationary run keeps the bot active and leaves Quit to the host.
## DM1 damage and movement

~~~powershell
tools\run-host.ps1 -Scenario stationary -LifeTest -Seconds 240
python tools/check-stationary.py out/runs/20261220-204044-stationary --life
~~~

Follow the isolated stationary procedure. Leave the host idle after Fire. LifeTest includes the audit, applies 25 then 75 damage through the host routine, requests forward for one second after recovery and requests Quit at 25 seconds. Use the new run directory for replay. Automatic respawn also runs in ordinary stationary mode. Controlled damage requires LifeTest. NavTest exercises movement separately.
## DM1 navigation

~~~powershell
tools\run-host.ps1 -Scenario stationary -NavTest -Seconds 240
python tools/check-stationary.py out/runs/20261220-204555-stationary --nav
~~~

Follow the isolated stationary procedure. Leave the host idle after Fire. NavTest includes the scoreboard and disposal audit. It probes four directions and a quarter turn, roams from second 10 through 55 and requests Quit at 60. Use the actual directory for replay. A blocked calibration direction or a run without stalls leaves the corresponding check unverified.

## DM1 health pickups

~~~powershell
tools\run-host.ps1 -Scenario stationary -PickupTest -Seconds 240
python tools/check-stationary.py out/runs/20261220-210227-stationary --pickup
~~~

Use the isolated stationary procedure and leave the human idle after Fire. The test applies 55 damage to the bot once, seeks health through second 55 and requests Quit at 60. Replay the actual archive. Require a tracked approach, matching health gain, scoreboard membership and clean disposal. Spawn location affects reachability.

## DM1 inventory and floor changes

~~~powershell
tools\run-host.ps1 -Scenario stationary -GearTest -Seconds 240
tools\run-host.ps1 -Scenario stationary -RampTest -Seconds 240
python tools/check-stationary.py out/runs/20261220-210926-stationary --gear
python tools/check-stationary.py out/runs/20261220-211854-stationary --gear --crossing
~~~

Run one private match at a time. Leave the host idle after Fire. Both modes use the health trial's initial wound, stop steering at 95 seconds and request Quit at 100. GearTest accepts the first spawn. RampTest can use up to 12 controlled bot deaths and engine respawns before starting to seek a ramp spawn. After six retries it also accepts the armor ledge. No placement writes.

Use the actual run directory. Add `--crossing` to `--gear` to require an inventory gain after changing elevation by at least 12 units with three or more waypoint events on one goal.

## Private DM1 combat

~~~powershell
tools\run-host.ps1 -Scenario stationary -CombatTest -Seconds 300
tools\run-host.ps1 -Scenario stationary -DuelTest -Seconds 300
~~~

Use one mode per isolated match. Enter play with Fire and leave the host idle, including after death. CombatTest roams between encounters. DuelTest additionally retries separated spawns by applying lethal damage only to the bot up to 16 times before its first confirmed shot. Both stop attacking after one host death or 95 seconds, request Quit at 100 and use the scoreboard audit.

Replay with `python tools/check-stationary.py out/runs/<run> --combat`. Require visible shots, ammunition consumption, matching aim, host death and a point for the bot.

## Continuous private DM1

~~~powershell
tools\run-host.ps1 -Scenario stationary -LoopTest -Seconds 600
python tools/check-stationary.py out/runs/<run> --loop
~~~

Use the isolated DM1 host. Press Fire to enter and hold Fire briefly to respawn after death. Record whether the host moved. LoopTest excludes scripted wounds and spawn retries. The audit requests Quit after 420 seconds or 12 seconds after a host death with at least two points and a tracked pickup. Check movement, a tracked inventory gain, blocked sight, a credited kill, a live host respawn, fresh engagement and another credited kill before disposal.

## Private DM1 firefight

~~~powershell
tools\run-host.ps1 -Scenario stationary -FirefightTest -Seconds 480
python tools/check-firefight.py out/runs/<run>
~~~

Enter the isolated DM1 host with Fire. Move, exchange shots with Station*, break sight around a corner and hold Fire to respawn. Quit is automatic at 240 seconds. Check actual lateral displacement, visible shots, HP or armor loss and a damaging reply within five seconds. Record human participation separately. The replay cannot identify who used the controls.

`python tools/check-timing.py out/runs/<baseline> out/runs/<trial>`

Compare steady movement across both players, check host rate restoration and local audio channels. Ask the listener to distinguish handgun and rifle reports from damage cues. Channel assignment alone cannot establish audibility.

In private firefights, strafe in both directions before and after respawn. Check for zero host roll during sustained strafing and listen for distinct shots without repeated damage grunts. Both players share the hurt mute. Death or another cue can still change the host cue byte. Check the restoration log for the cue and each surviving object.

## Private DM1 with configurable bots

```powershell
tools\run-host.ps1 -Scenario stationary -BotCount 4 -Seconds 480
python tools/check-two-bots.py out/runs/<run> --bots 4 --human
```

Choose 1 to 4 bots. Use the isolated DM1 host, press Fire, fight, respawn and allow the four-minute match to quit. Use the single firefight checker for one bot. For 2 to 4 bots, match `--bots` to the launch count. Check that each bot fired, bot kills include both host and rival, and all bots were disposed. Two bots also require full target coverage. `--human` requires a host frag and every bot to respawn.

Arena samples list HP and score in host, Stationary, Rook, Vega, Flint order. In combat lines `hostHp` describes the selected target. Compare `listenerRange` and `local` while two bots fight nearby and at a distance.

## DM1 weapon replay

`python tools/check-weapons.py out/runs/<run>`

Use the four-bot procedure above. Require a recorded rifle and SSM pickup, a same-target three-round rifle sequence and a visible SSM launch with a rocket debit in range. Pair shots with native sound IDs. Check teardown separately with the roster replay.

## DM1 spell replay

`python tools/check-powers.py out/runs/<run>`

`python tools/check-two-bots.py out/runs/<run> --bots 4 --human`

Use the four-bot firefight procedure. Require all three spells, same-life essence recovery and resumed gunfire from each bot. Check ownership, aim, range, debits, healing, timers and delays. The roster replay covers respawns and disposal. A cast records the intended target and the caster's HP before and after use. It cannot establish a hit.

## Private DM1 recovery

`python tools/check-supply.py out/runs/<run>`

Use the regular four-bot run for retreat, health, ammo and return fire. Run the roster check separately.

`tools\run-host.ps1 -Scenario stationary -BotCount 4 -LowAmmoTest -TestQuit -Seconds 300`

This 90-second test reduces the first stock 100-bullet inventory of each owned bot once to 0, 12, 0 and 12 respectively. Use the same supply replay to require both empty and low reserves followed by a native pickup and same-life pistol or rifle fire. The host keeps normal inventory.

## Four-bot spectator

`tools\run-host.ps1 -Scenario stationary -BotCount 4 -Spectator -Seconds 900`

Host private DM1. Leave Fire untouched to stay in the native spectator camera. Quit from the game menu when done. The match timer requests Quit after ten minutes.

`python tools/check-spectator.py out/runs/<run>`

Check the initial spectator interval for a five-member session, all four bot equipment samples, combat and camera exclusion. Compare equipment changes to visible gun shapes. A clip offset alone cannot establish what rendered.

## Private spectator navigation on DM1 through DM7

`powershell -NoProfile -ExecutionPolicy Bypass -File tools/run-host.ps1 -Scenario stationary -BotCount 4 -Spectator -Map DM7 -Seconds 900`

Select the same map in Start Game with TCP/IP and LAN bandwidth. Use one isolated host at a time. For DM2, DM4, DM6 and DM7 the runner temporarily substitutes the requested map in a copy of the isolated DM1 preset. It saves the selected preset as `original.mpc` in the run folder and restores it on exit. This exercises single-map free-for-all play. Leave Fire untouched. Use the spectator and navigation checks below with the archived run. Verify the cache against the selected name. In `check-navigation.py`, an encounter starts at the first positive sight sample for a bot pair or after a gap over three seconds for that pair. Either direction counts. Longest quiet time measures gaps between gunshots across all bots, including the opening and end of the sample. On DM6, divide `lane_adjacent` by `lane_samples` for the fraction of central route samples preceded by another from that bot within 650 ms. On DM2, `south_circles` counts tracks closing in the lower south room. On DM4, divide `gallery_return_ms` by `gallery_ms` for returns at rounded Y 1064. Missing counters mean zero. A zero denominator means no coverage.

For DM4 only, add `-GalleryTest` to the four-bot spectator command with `-Map DM4`. After 120 seconds a bot near the upper spawn can follow the recorded approach for up to 6.5 seconds. Check `ramp=approach`, then normal `ramp=gallery` and `ramp=fork` on the same actor followed by a pose past Z 1508 toward decreasing Z. No placement writes. Compare only the first 120 seconds for unassisted play.

## DM3 and DM5 spectator navigation

`powershell -NoProfile -ExecutionPolicy Bypass -File tools/run-host.ps1 -Scenario stationary -BotCount 4 -Spectator -DM3 -Seconds 900`

Select DM3 under Start Game. For DM5 replace `-DM3` with `-DM5` and select DM5. Leave Fire untouched. Check for the selected map and four parsed joins in dm1-bot.log. Both disable DM1 ramps, corner hints and ladder targets. On DM3 check the same actor for ladder contact, ascent from Y 976 and a `ladder=landed` outside the shaft at Y 1040. Check `loop=cut` for waypoint skips and `survey` for cumulative failures, the subset from blocked forward movement (`corners`) and matching queries (`riskHits`). Repeated queries can match one failure. Without a valid cache they start empty. DM1 starts with recorded routes.

`build\stationary-test.exe DM3 "$env:LOCALAPPDATA/requiembot/DM3.waypoints"`

Use the matching map name and file. Check `survey=` for `saved=1`, then `loaded=1` with the same node count on restart. The test counts starting nodes with a reachable elevation change of at least 12 units in each direction. Verify actual traversal separately with matching actor, target, waypoint and inventory gain events.

## DM1 spectator navigation

`python tools/check-navigation.py out/runs/<run> 120000`

Compare equal durations in milliseconds. Use continuous living movement commands outside raised firing poses. Confined time is within four units over the preceding second. Return time is within eight units of a sample two to six seconds earlier after traveling more than 16 units away. These measures include legitimate backtracking. Compare pickups, shots and movement per bot too.

Count a possible circle when an X/Z path returns within seven units after at least 1.8 seconds, encloses over 60 square units and has circularity above 0.38. Reset after a count. An escape requires ten units of displacement within two seconds of a stall or loop signal. Neither measure proves a collision.

The total includes both `circles_level` (start and end heights within two units) and `circles_height_change`. The DM5 subsets `rocket_level` and `rocket_height_change` use the closing position inside X 2500-2595, Y 1055-1066, Z 1390-1448. Missing counters mean zero. A ramp crossing can close a horizontal loop.
