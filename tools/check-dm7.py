"""Trace continuous DM7 crossings between the two main floors."""
import math
import re
import sys
from pathlib import Path


def crossings(lines):
    last, floor = {}, {}
    for line in lines:
        if not line.startswith("pose=bot "):
            continue
        fields = dict(re.findall(r"(\w+)=(\S+)", line))
        actor, ms = int(fields["actor"]), int(fields["ms"])
        pos = tuple(map(float, fields["pos"].split(",")))
        prev, point = last.get(actor, (ms, pos))
        if float(fields["hp"]) <= 0 or not 0 <= ms - prev <= 200 or math.dist(pos, point) > 10:
            floor.pop(actor, None)
        last[actor] = ms, pos
        if float(fields["hp"]) <= 0:
            continue
        x, y, z = pos
        if min(abs(y - 1024), abs(y - 1040)) > 0.6:
            continue
        start, (sx, sy, sz) = floor.get(actor, (ms, pos))
        floor[actor] = ms, pos
        if abs(sy - y) < 14 or ms - start > 4000:
            continue
        ramp = (1970 < min(x, sx) and max(x, sx) < 2030
                and 1614 < min(z, sz) and max(z, sz) < 1635
                and (sx - x if y > sy else x - sx) > 20)
        yield actor, start, ms, "up" if y > sy else "down", "ramp" if ramp else "other", \
            tuple(map(round, (sx, sy, sz))), tuple(map(round, pos))


if __name__ == "__main__":
    if len(sys.argv) < 2:
        raise SystemExit("usage: check-dm7.py RUN_DIR [RUN_DIR ...]")
    for directory in sys.argv[1:]:
        with (Path(directory) / "dm1-bot.log").open() as log:
            if not any(line.startswith("DM7 build verified") for line in log):
                raise SystemExit(f"{directory} missing DM7 verification")
            print(directory)
            for row in crossings(log):
                if row[2] <= 120000:
                    print(*row)
