"""Report horizontal motion during short runs, keeping each room track separate."""
from collections import defaultdict
import csv
import math
from pathlib import Path
from statistics import median
import sys


def analyze(path):
    tracks = defaultdict(list)
    with path.open() as stream:
        for t, track, table, x, y, z in csv.reader(stream):
            tracks[table,track].append((int(t)/1000, (float(x), float(z))))
    groups = defaultdict(list)
    for (table,track), rows in tracks.items():
        windows = []
        for i in range(2,len(rows)-2):
            window = rows[i-2:i+3]
            dt = [b[0]-a[0] for a,b in zip(window, window[1:])]
            if min(dt)<8 or max(dt)>24:
                continue
            # Require travel in both halves to exclude stops, starts and teleports.
            d = [math.dist(window[j][1],window[j+2][1]) for j in (0,2)]
            if min(d)<.25 or max(d)>4:
                continue
            step = math.dist(window[1][1],window[2][1])
            windows.append((dt[1],step))
        if windows:
            groups[table].extend(windows)
            if table=="1280e0":
                report("player "+track,windows)
    for table,windows in groups.items():
        report(table,windows)


def report(name,windows):
    held = sum(d<.01 for _,d in windows)
    print(f"{name} held {held}/{len(windows)} ({held/len(windows):.1%}), "
          f"median poll {median(t for t,_ in windows):.1f} ms, "
          f"median step {median(d for _,d in windows):.3f}")


if __name__ == "__main__":
    for directory in sys.argv[1:]:
        print(directory)
        analyze(Path(directory)/"motion.csv")
