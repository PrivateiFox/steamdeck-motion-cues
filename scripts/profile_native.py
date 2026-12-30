#!/usr/bin/env python3
"""Read-only one-second process CPU, GPU and power samples on SteamOS."""
import argparse
import csv
import glob
from pathlib import Path
import os
import re
import sys
import time

def read_number(path, divisor=1):
    try:
        return float(Path(path).read_text().strip()) / divisor
    except (OSError, ValueError):
        return ""

def processes():
    result = {}
    for entry in Path("/proc").iterdir():
        if not entry.name.isdigit():
            continue
        try:
            # stat comm can contain spaces or parentheses; split at final ')'.
            raw = (entry / "stat").read_text()
            end = raw.rindex(")")
            name = raw[raw.index("(")+1:end]
            if name not in ("gamescope", "SteamDeckMotion"):
                continue
            fields = raw[end+2:].split()
            # /proc/pid/stat fields 14, 15 and 22, with fields[0] == state.
            result[(name, entry.name, fields[19])] = int(fields[11])+int(fields[12])
        except (OSError, ValueError, IndexError):
            continue
    return result

def metrics():
    paths = {}
    for device in sorted(glob.glob("/sys/class/drm/card[0-9]*/device")):
        card = Path(device).parent.name
        busy = Path(device)/"gpu_busy_percent"
        if busy.is_file():
            paths[card+"_busy_pct"] = (busy, 1)
        for path in sorted(Path(device).glob("hwmon/hwmon*/power*_*")):
            if not re.fullmatch(r"power[0-9]+_(average|input)",path.name):
                continue
            paths[card+"_"+path.parent.name+"_"+path.name+"_watts"] = (path,1000000)
    for path in sorted(Path("/sys/class/power_supply").glob("BAT*/power_now")):
        paths[path.parent.name+"_power_watts"] = (path,1000000)
    return paths

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--label", required=True)
    parser.add_argument("--seconds", type=int, default=72)
    args = parser.parse_args()
    if not 1 <= args.seconds <= 600:
        parser.error("seconds must be 1–600")
    paths = metrics()
    writer = csv.writer(sys.stdout)
    writer.writerow(["label","elapsed_s","gamescope_cpu_pct","renderer_cpu_pct",*paths])
    previous = processes()
    last = start = time.monotonic()
    ticks = os.sysconf("SC_CLK_TCK")
    for i in range(1, args.seconds+1):
        time.sleep(max(0,start+i-time.monotonic()))
        current = processes()
        now = time.monotonic()
        totals = {name:0.0 for name in ("gamescope","SteamDeckMotion")}
        for key,value in current.items():
            if key in previous:
                totals[key[0]] += max(0,value-previous[key])*100/(ticks*(now-last))
        writer.writerow([args.label,round(now-start,2),
                         round(totals["gamescope"],2),round(totals["SteamDeckMotion"],2),
                         *(read_number(*path) for path in paths.values())])
        sys.stdout.flush()
        previous,last = current,now

if __name__ == "__main__":
    main()
