"""Compare displacement, native clip progression and player cues in an isolated DM1 log."""
import math
from collections import Counter
import sys
from pathlib import Path


def position(row):
    return tuple(map(float, row["pos"].split(",")))[::2]


def summarize(lines):
    last = {}
    counts = {"host": Counter(), "bot": Counter()}
    clips = Counter()
    for line in lines:
        if not line.startswith("pose="):
            continue
        row = dict(part.split("=", 1) for part in line.split())
        name = row["pose"]
        prev = last.get(name)
        last[name] = row
        if not prev or int(row["ms"])-int(prev["ms"]) > 200:
            continue
        stats = counts[name]
        if row["cue"] != prev["cue"]:
            stats["cue changes"] += 1
            if int(row["hp"]) < int(prev["hp"]):
                stats["with HP loss"] += 1
        if not int(row["hp"]) or not int(prev["hp"]):
            continue
        d = math.dist(position(row), position(prev))
        if not .5 < d < 12:
            continue
        stats["moving"] += 1
        if max(map(abs, map(float, row["velocity"].split(",")))) > .01:
            stats["native speed above threshold"] += 1
        if row.get("slot") in ("0", "4", "68", "72"):
            stats["moving clip"] += 1
        if row.get("walk") == "1":
            stats["walking signal"] += 1
        if row["clip"] == prev["clip"] and float(row["phase"]) > float(prev["phase"]):
            stats["same clip advancing"] += 1
        if name == "bot":
            clips[row.get("slot",row["clip"])] += 1
    return counts, clips


if __name__ == "__main__":
    counts, clips = summarize((Path(sys.argv[1]) / "dm1-bot.log").read_text().splitlines())
    if not counts["bot"]["moving"]:
        sys.exit("No moving bot samples")
    for actor, stats in counts.items():
        print(actor, dict(stats))
    print("Moving bot clips within this process", clips)
