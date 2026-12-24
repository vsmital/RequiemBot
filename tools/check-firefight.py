"""Replay a private DM1 firefight. Player identity requires separate confirmation."""
import math
from pathlib import Path
import subprocess
import sys


def point(row, key):
    return tuple(map(float, row[key].split(",")))


def replay(lines):
    if any(line.startswith("hurt muted=") for line in lines):
        if ("hurt muted=1" not in lines or "hurt restored=1" not in lines or
                "cue protection restore failed" in lines):
            sys.exit("Hurt cue setup or restoration failed")
        for field in (0x27c, 0x9ac):
            if f"strafe tilt off offset={field}" not in lines:
                sys.exit(f"Missing tilt override at {field:#x}")
            restored = f"strafe tilt restored offset={field}" in lines
            print(f"Tilt {field:#x} restored on live object={restored}")
        rolls = [float(line.split("roll=")[1]) for line in lines if line.startswith("host strafe ms=")]
        print(f"Host strafe samples {len(rolls)}, nonzero roll {sum(x != 0 for x in rolls)}")
    changes = rapid = 0
    forward = side_only = visible_ms = 0
    cues = []
    sound_ids = set()
    previous_cue = None
    earliest = 0
    last_command = None
    prev = None
    active = False
    seen = -10000
    shot_at = -10000
    hits, incoming, starts = [], [], []
    shots = strafes = evasions = pursuit = moving = 0
    last_hurt = -10000
    for line in lines:
        if line.startswith("pose=host "):
            pose = dict(t.split("=", 1) for t in line.split())
            if previous_cue is not None and pose["cue"] != previous_cue:
                cues.append(int(pose["ms"]))
            previous_cue = pose["cue"]
        if line.startswith("weaponCue="):
            audio = dict(t.split("=", 1) for t in line.split())
            sound_ids.add(int(audio["weaponCue"]))
            if int(audio["ms"]) < earliest:
                sys.exit("Shot before burst delay expired")
            earliest = int(audio["ms"]) + int(audio["delay"])
        if line.startswith("command="):
            mask, _, stamp = line.split()[:3]
            now = int(stamp.split("=")[1])
            if mask in ("command=1", "command=2", "command=16", "command=32", "command=17", "command=33"):
                if last_command is not None:
                    changes += 1
                    rapid += now-last_command < 150
                last_command = now
            else:
                last_command = None
        if line.startswith(("combat=retry", "ramp-retry", "pickup-start", "before ")):
            sys.exit("Unexpected scripted damage")
        if line.startswith(("death ", "alive ")):
            last_command = None
            active = False
            prev = None
            seen = -10000
        if not line.startswith("combat="):
            continue
        r = dict(f.split("=", 1) for f in line.split())
        event, now = r["combat"], int(r["ms"])
        visible = r["los"] == "1"
        if visible:
            seen = now
        if event == "engage":
            if not visible or r["hostDead"] != "0":
                sys.exit("Invalid acquisition")
            active = True
            starts.append(now)
        if event in ("resume", "down", "respawn"):
            active = False
        if event in ("down", "respawn"):
            seen = -10000
        if event == "pursue":
            if active or visible or now-seen>3450 or r["hostDead"] != "0":
                sys.exit("Invalid pursuit")
            pursuit += 1
        if event in ("select", "trigger", "shot") and (not active or not visible):
            sys.exit("Weapon action without sight")
        if event == "shot":
            shots += 1
            if (not prev or int(r["shots"]) != shots or int(prev["ammo"]) <= int(r["ammo"])
                    or now-shot_at < 250 or prev["hostDead"] != "0"):
                sys.exit("Invalid shot sequence")
            shot_at = now
            if int(r["hostHp"]) < int(prev["hostHp"]):
                hits.append(now)
        if event == "hurt" and prev and (int(r["botHp"]) < int(prev["botHp"]) or
                                         int(r["armor"]) < int(prev["armor"])):
            last_hurt = now
            incoming.append(now)
        if prev and 0 < now-int(prev["ms"]) <= 300 and prev["los"] == "1":
            x, _, z = point(prev, "pos")
            a, _, b = point(r, "pos")
            yaw = math.radians(float(prev["yaw"]))
            lateral = (a-x)*math.cos(yaw) - (b-z)*math.sin(yaw)
            if visible and math.dist(point(r,"host"),point(prev,"host")) > 2:
                moving += 1
            mask = int(prev["mask"])
            if visible:
                dt = now-int(prev["ms"])
                visible_ms += dt
                if mask & 1:
                    forward += dt
                elif mask & 48:
                    side_only += dt
            if mask & 48 and lateral*(1 if mask & 32 else -1)>1:
                strafes += 1
                if prev["action"] == "evade" and now-last_hurt < 1000:
                    evasions += 1
        prev = r
    print(f"Movement command changes {changes}, within 150 ms of previous command {rapid}")
    print(f"Visible combat {visible_ms} ms, forward including diagonal {forward} ms, sideways only {side_only} ms")
    if previous_cue is not None:
        replies = sum(any(0 <= c-t < 160 for c in cues) for t in hits)
        print(f"Host cue change within 160 ms of {replies}/{len(hits)} damaging shots")
    if sound_ids:
        print("Selected weapon sound IDs", sorted(sound_ids))
    exchanged = any(abs(a-b)<5000 for a in hits for b in incoming)
    print(f"Acquisitions at {starts} ms, {shots} shots, {len(hits)} damaging shots, "
          f"{len(incoming)} incoming damage samples, exchange={exchanged}")
    print(f"Moving target intervals {moving}, lateral intervals {strafes}, "
          f"evasive intervals {evasions}, pursuit samples {pursuit}")
    if not (exchanged and moving and strafes and evasions):
        sys.exit("Incomplete moving firefight")


if __name__ == "__main__":
    run = Path(sys.argv[1])
    subprocess.run([sys.executable, Path(__file__).with_name("check-stationary.py"),
                    run, "--audit"], check=True)
    replay((run / "dm1-bot.log").read_text().splitlines())
