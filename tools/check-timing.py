"""Report timing in overlapping three-sample windows of uninterrupted movement."""
from collections import Counter
import math
from pathlib import Path
import statistics
import sys


def windows(samples):
    for a,b,c in zip(samples,samples[1:],samples[2:]):
        if int(c["ms"])-int(a["ms"]) > 175:
            continue
        if not int(a["mask"]) & 51 or a["mask"] != b["mask"] or b["mask"] != c["mask"]:
            continue
        if any(int(r["hp"]) <= 0 for r in (a,b,c)):
            continue
        x,y,z = [tuple(map(float,r["pos"].split(",")))[::2] for r in (a,b,c)]
        if 1 < math.dist(x,z) < 12:
            yield int(b["ms"])-int(a["ms"]), math.dist(x,y)


def analyze(lines):
    poses = {"bot": [], "host": []}
    rates = []
    effects = Counter()
    for line in lines:
        if not line.startswith(("pose=", "hostRate=", "weaponCue=")):
            continue
        r = dict(t.split("=",1) for t in line.split())
        if "pose" in r:
            poses[r["pose"]].append(r)
        elif "hostRate" in r:
            rates.append((int(r["hostRate"]),int(r["period"])))
        elif r.get("local") == "1":
            effects[(r["weaponCue"], "assigned" if int(r["channel"]) else "failed")] += 1
        elif r.get("local") == "0":
            effects[(r["weaponCue"], "positional")] += 1
    print("Rate and period", rates, "weapon playback", dict(effects))
    for name,samples in poses.items():
        w = list(windows(samples))
        if w:
            held = sum(d < .08 for _,d in w)
            dt = statistics.median(t for t,_ in w)
            print(f"{name} near-still first intervals {held}/{len(w)} ({held/len(w):.2%}), median interval {dt} ms")


if __name__ == "__main__":
    for directory in sys.argv[1:]:
        print(directory)
        analyze((Path(directory)/"dm1-bot.log").read_text().splitlines())
