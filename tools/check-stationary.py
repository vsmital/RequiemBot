"""Check an isolated DM1 spawn against both archived logs."""
import sys
from pathlib import Path

run = Path(sys.argv[1])
if "--crossing" in sys.argv and "--gear" not in sys.argv:
    sys.exit("--crossing requires --gear")
events = (run / "dm1-bot.log").read_text().splitlines()
if events.count("second id matches=1 first local=1") != 1:
    sys.exit("Missing or repeated roster match")
trace = iter(events)
for event in ("DM1 build verified", "session flags=544 population=1",
              "local registration result=0",
              "Tick0 size=60 parsed=60 objects=0 ids=4", "send bytes=25 result=0",
              "host received bytes=25", "send bytes=9 result=0", "host received bytes=9"):
    if event not in trace:
        sys.exit(f"Missing or out of order: {event}")

start = end = closed = retained = None
for line in (run / "requiembot.log").read_text().splitlines():
    stamp, *fields = line.split()
    if not stamp.endswith("ms"):
        continue
    row = dict(f.split("=", 1) for f in fields if "=" in f)
    ms = int(stamp[:-2])
    if start is not None and row.get("session") == "0":
        closed = ms
        break
    if row.get("otherState") != "1":
        if start is not None:
            if row.get("count")=="0" and row.get("state")=="0":
                continue
            if all(row.get(k) == v for k,v in dict(count="1", local="1", player="2",
                    object="1", ready="1", retained="1", priorRetained="1").items()):
                retained = ms
            break
        continue
    for field in ("state role mapFlag session local ready object matches unique identity "
                  "other otherReady otherObject").split():
        if row.get(field) != "1":
            sys.exit(f"{stamp} invalid {field}")
    if any(row.get(k) != v for k,v in dict(count="2", player="2", mode="0", retries="0").items()):
        sys.exit(f"{stamp} invalid active pair")
    if start is None:
        start = ms
    end = ms
if start is None or end - start < 10000:
    sys.exit("No stable active pair for ten seconds")
print(f"DM1 handshake passed, active pair sampled over {end-start} ms")
print(f"Direct session close observed at {closed} ms" if closed else "Direct session close unverified")

if retained:
    print(f"Prior member retained at {retained} ms with human active")

if "--keepalive" in sys.argv:
    if retained or end-start < 150000 or closed is None:
        sys.exit("Need a 150 s pair followed by session close")
    for _ in range(5):
        sample = next((e for e in trace if e.startswith("idle elapsed=")), None)
        if not sample or not 29000 <= int(sample.split("age=")[1]) <= 35000:
            sys.exit("Unexpected activity age")
        if "send bytes=8 result=0" not in trace or "host received bytes=8" not in trace:
            sys.exit("Incomplete idle exchange")
    if not any(e.startswith("test Quit elapsed=") for e in trace):
        sys.exit("Missing test Quit")
    if any(e.startswith("send ") for e in trace):
        sys.exit("Send after Quit")
    print("Five idle exchanges and match exit passed")
life = "--life" in sys.argv
loop = "--loop" in sys.argv
if loop or life or any(opt in sys.argv for opt in ("--audit", "--nav", "--pickup", "--gear", "--combat")):
    if closed is None or retained or end-start < (15000 if life else 50000):
        sys.exit("Need a 50 s active pair followed by session close")
    for event in ("scoreboard pair=1", "observing close", "bot destroy remove=1 attached=0",
                  "bot destructor returned flags=1", "retired, session present=0"):
        if events.count(event) != 1 or event not in trace:
            sys.exit(f"Missing, repeated or out of order: {event}")
    quit_index = next((i for i,e in enumerate(events) if e.startswith("test Quit elapsed=")), None)
    if quit_index is None or quit_index >= events.index("bot destroy remove=1 attached=0"):
        sys.exit("Missing Quit before disposal")
    if any(e.startswith("send ") for e in events[quit_index:]) or list(run.glob("*.dmp")):
        sys.exit("Unexpected send or crash dump")
    print("Scoreboard membership, object detachment, destructor return and retirement passed")

if loop or "--combat" in sys.argv:
    import math

    shots = blocked = 0
    down = False
    prior = None
    kills = pickups = respawns = life_start = 0
    engaged = False
    goal = None
    first_pos = None
    moved = False
    for line in events[:quit_index]:
        if loop and line.startswith(("combat=retry","ramp-retry","pickup-start","before ")):
            sys.exit("Scripted damage during loop")
        if loop and line.startswith("loop="):
            route = dict(f.split("=", 1) for f in line.split())
            if route["loop"] == "goal":
                goal = route["target"]
            if route["loop"] == "collected":
                if (goal != route["target"] or float(route["range"]) >= 8 or
                        int(route["after"]) <= int(route["before"])):
                    sys.exit("Missing pickup approach or inventory gain")
                pickups += 1
                goal = None
        if not line.startswith("combat="):
            continue
        r = dict(f.split("=", 1) for f in line.split() if "=" in f)
        event = r["combat"]
        if loop:
            pos = tuple(map(float,r["pos"].split(",")))
            first_pos = first_pos or pos
            moved |= math.dist(first_pos,pos) > 25
            if event == "respawn":
                if not down or r["hostDead"] != "0" or int(r["hostHp"]) <= 0:
                    sys.exit("Invalid host respawn")
                down = False
                respawns += 1
                life_start = shots
            if event == "engage":
                if down or r["los"] != "1" or r["hostDead"] != "0":
                    sys.exit("Invalid acquisition")
                engaged = True
            if event == "resume":
                engaged = False
            if event in ("select","shot","trigger") and not engaged:
                sys.exit("Fire without acquisition")
        if down and (int(r["shots"]) != shots or int(r["ammo"]) < int(prior["ammo"])):
            sys.exit("Fire continued after death")
        if event == "retry" and (shots or r["los"] != "0"):
            sys.exit("Unexpected spawn retry")
        if event == "track" and r["los"]=="0":
            blocked += 1
        if event in ("shot","trigger","select") and (down or r["los"]!="1" or r["weapon"] not in ("1","2")):
            sys.exit("Invalid combat action")
        if event == "shot":
            if not prior or int(r["ammo"]) >= int(prior["ammo"]) or int(r["shots"])!=shots+1:
                sys.exit("No matching ammo consumption")
            if shots and int(r["ms"]) - last_shot < 250:
                sys.exit("Shot interval too short")
            if shots == life_start:
                score = int(prior["score"])
                initial = int(prior["hostHp"])
                first = int(r["ms"])
                if initial <= 0 or prior["hostDead"] != "0":
                    sys.exit("Target already dead")
            last_shot = int(r["ms"])
            x,y,z = map(float,r["pos"].split(","))
            a,b,c = map(float,r["host"].split(","))
            yaw = math.degrees(math.atan2(a-x,c-z))
            pitch = math.degrees(math.atan2(y+2-b,math.hypot(a-x,c-z)))
            if not (abs(math.remainder(yaw-float(r["yaw"]),360))<1 and abs(pitch-float(r["pitch"]))<1):
                sys.exit("Shot off target")
            shots += 1
        if event == "down" and not down:
            if shots == life_start or r["hostHp"]!="0" or r["hostDead"]!="1" or int(r["score"])!=score+1:
                sys.exit("No credited kill")
            down = True
            engaged = False
            kills += 1
            print(f"{shots-life_start} shots, {initial} HP to zero, score {score} to {score+1}, {int(r['ms'])-first} ms")
        prior = r
    if loop:
        print(f"{kills} kills, {respawns} respawns, {pickups} pickups, movement={moved}")
        if not (kills >= 2 and respawns and pickups and moved and blocked):
            sys.exit("Incomplete autonomous loop")
    elif not down:
        sys.exit("Missing combat kill")
    print(f"{blocked} obstructed samples")

if "--gear" in sys.argv:
    import math
    from collections import Counter

    if end-start < 90000 or not any(e.startswith("pickup-start ") for e in events[:quit_index]):
        sys.exit("Incomplete equipment trial")

    def parse(line):
        return dict(f.split("=", 1) for f in line.split() if "=" in f)

    def point(row):
        x,y,z = map(float, row["pos"].split(","))
        if not all(map(math.isfinite, (x,y,z))):
            sys.exit("Invalid location")
        return complex(x,z), y

    items = {r["item"]:r for r in map(parse, events[:quit_index]) if "item" in r}
    hits = Counter()
    goal = None
    crossings = nodes = 0
    for r in map(parse, events[:quit_index]):
        if "gear" not in r:
            continue
        if r["humanHp"]!="100" or r["dead"]!="0":
            sys.exit("Unexpected damage or death")
        nodes = max(nodes, int(r["nodes"]))
        if r["gear"]=="goal":
            goal = r
            steps = 0
            last_step = int(r["step"])
        if r["gear"] in ("lost","defer"):
            goal = None
        if r["gear"]=="waypoint" and goal and goal["target"]==r["target"]:
            if not (last_step<int(r["step"])<=int(goal["path"])):
                sys.exit("Invalid waypoint progression")
            last_step = int(r["step"])
            steps += 1
        if r["gear"]!="collected":
            continue
        target = r["target"]
        if not goal or goal["target"]!=target or target not in items:
            sys.exit("Untracked collection")
        item = items[target]
        t = int(item["type"])
        if item["type"]!=r["type"] or int(r["ms"])<=int(goal["ms"]):
            sys.exit("Invalid target or time")
        p,y = point(goal)
        q,z = point(r)
        dest,h = point(item)
        if abs(q-dest)>=8 or abs(z-h)>=8:
            sys.exit("Outside contact radius")
        if 12<=t<=19:
            category = "weapon"
            mask = 1 << min(7,t-11)
            def value(row):
                return int(row["weapons"]) & mask
        elif t in (7,24,25,26,27):
            category = "ammo"
            slot = {7:0,24:2,25:1,26:4,27:3}[t]
            def value(row):
                return int(row["ammo"].split(",")[slot])
        elif t in (2,6,4,11):
            category = "armor" if t in (2,6) else "hp"
            def value(row):
                return int(row[category])
        else:
            sys.exit("Unknown type")
        if not (value(goal)<=int(r["before"])<int(r["after"])==value(r)):
            sys.exit("Missing inventory change")
        if abs(p-dest)>abs(q-dest)+1:
            hits[category]+=1
            if abs(y-z)>=12 and steps>=3:
                crossings+=1
            print(f"{category} {target} range {abs(p-dest):.1f} to {abs(q-dest):.1f}, Y {y:g} to {z:g}, {steps} waypoint events")
        goal = None
    print(f"{nodes} nodes, {crossings} floor changes to pickups, {dict(hits)}")
    if not 24<nodes<=512 or not any(hits[k] for k in ("weapon","armor","ammo")):
        sys.exit("No directed equipment pickup")
    if "--crossing" in sys.argv and not crossings:
        sys.exit("No confirmed cross-floor collection")

if "--pickup" in sys.argv:
    import math

    def fields(line):
        return dict(f.split("=", 1) for f in line.split() if "=" in f)

    items = {r["item"]: r for r in map(fields, events[:quit_index]) if "item" in r}
    goal = None
    hits = nodes = 0
    for line in events[:quit_index]:
        if not line.startswith("route="):
            continue
        r = fields(line)
        nodes = max(nodes, int(r["nodes"]))
        if r["humanHp"] != "100" or r["dead"] != "0":
            sys.exit("Unexpected damage or death")
        if r["route"] in ("lost", "defer"):
            goal = None
        if r["route"] == "goal":
            goal = r
        if r["route"] != "collected":
            continue
        target = r["target"]
        if not goal or target != goal["target"] or target not in items:
            sys.exit("Untracked pickup")
        item = items[target]
        gain = {"4": 10, "11": 40}.get(item["type"])
        if not gain or r["type"] != item["type"] or int(r["hp"]) != int(goal["hp"])+gain:
            sys.exit("Unexpected pickup health change")
        def distance(row):
            x,y,z = map(float, row["pos"].split(","))
            a,b,c = map(float, item["pos"].split(","))
            if not abs(y-b)<8:
                sys.exit("Wrong floor")
            return math.hypot(x-a,z-c)
        start_range, end_range = distance(goal), distance(r)
        if not (end_range < 8 and start_range > end_range+1 and int(r["ms"]) > int(goal["ms"])):
            sys.exit("No directed approach")
        hits += 1
        print(f"Pickup {target}, range {start_range:.2f} to {end_range:.2f}, +{gain} HP")
        goal = None
    if not hits or not 1 <= nodes <= 256:
        sys.exit("Missing pickup or waypoint evidence")
    print(f"{hits} collections, {nodes} waypoints")

if life:
    import math

    expected = [
        ("before", 100, 0), ("after", 75, 0), ("before", 75, 0),
        ("after", 0, 1), ("death", 0, 1), ("command=1024", 0, 1),
        ("alive", 100, 0), ("command=0", 100, 0), ("command=1", 100, 0),
        ("command=0", 100, 0), ("settled", 100, 0)
    ]
    samples = [e for e in events[:quit_index] if " humanHp=" in e]
    if len(samples) != len(expected):
        sys.exit("Incomplete or repeated life sequence")
    times, positions = [], []
    for line, (label, hp, dead) in zip(samples, expected):
        row = dict(f.split("=", 1) for f in line.split() if "=" in f)
        if (line.split()[0], int(row["hp"]), int(row["dead"]), row["humanHp"]) != (label, hp, dead, "100"):
            sys.exit("Unexpected life sample: " + line)
        times.append(int(row["ms"]))
        pos = tuple(map(float, row["pos"].split(",")))
        if len(pos) != 3 or not all(map(math.isfinite, pos)):
            sys.exit("Invalid position")
        positions.append(pos)
    if times != sorted(times) or times[5]-times[4] < 2000 or times[6]-times[5] > 1000:
        sys.exit("Unexpected respawn timing")
    distance = math.dist(positions[8][::2], positions[9][::2])
    if not 500 <= times[9]-times[8] <= 1500 or distance < 0.1:
        sys.exit("No measurable horizontal walk in expected window")
    print(f"Life cycle passed, respawn response {times[6]-times[5]} ms, walk {distance:.2f} units")

if "--nav" in sys.argv:
    import math

    def xz(row):
        x, y, z = map(float, row["pos"].split(","))
        if not all(map(math.isfinite, (x, y, z))):
            sys.exit("Invalid location")
        return complex(x, z)

    rows = [dict(f.split("=", 1) for f in line.split() if "=" in f)
            for line in events[:quit_index] if line.startswith(("nav=", "command="))]
    commands = [r for r in rows if "command" in r]
    nav = [r for r in rows if "nav" in r]
    if [r["command"] for r in commands[:10]] != "1 0 2 0 16 0 32 0 1 0".split():
        sys.exit("Missing movement probes")
    if commands[-1]["command"] != "0" or int(commands[-1]["ms"]) < 55000:
        sys.exit("Missing stop")
    for i, offset in enumerate((0, 180, -90, 90, 0)):
        a, b = commands[2*i:2*i+2]
        delta = xz(b)-xz(a)
        yaw = math.radians(float(nav[i]["yaw"])+offset)
        projection = delta.real*math.sin(yaw) + delta.imag*math.cos(yaw)
        if nav[i]["nav"] != "probe" or projection < 1:
            sys.exit(f"Probe {i} obstructed or wrong direction")
        print(f"Probe {i+1} displacement {abs(delta):.2f}, projected {projection:.2f}")
    if abs((float(nav[4]["yaw"])-float(nav[0]["yaw"]))%360-90)>1:
        sys.exit("Quarter turn missing")
    path = nav[5:]
    recovered = 0
    for i, row in enumerate(path):
        if row["nav"] == "blocked":
            if not i or abs(xz(row)-xz(path[i-1])) >= 2.05:
                sys.exit("Inconsistent stall")
            if [r["nav"] for r in path[i+1:i+4]] == ["sidestep", "redirect", "progress"]:
                if abs(xz(path[i+3])-xz(path[i+2])) >= 2:
                    recovered += 1
    distance = sum(abs(xz(b)-xz(a)) for a,b in zip(path,path[1:]))
    stalls = sum(r["nav"]=="blocked" for r in path)
    print(f"Sampled XZ path {distance:.2f}, stalls {stalls}, immediate recoveries {recovered}")
    if not recovered:
        sys.exit("Recovery unverified")
