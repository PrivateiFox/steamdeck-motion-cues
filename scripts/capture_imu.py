#!/usr/bin/env python3
"""Read-only capture of Legion Go S virtual-controller IMU axes, not inputs."""
import argparse
import csv
import os
from pathlib import Path
import select
import struct
import sys
import time

p = argparse.ArgumentParser()
p.add_argument('--seconds', type=float, default=20)
args = p.parse_args()
if not 1 <= args.seconds <= 120:
    p.error('seconds must be 1–120')
paths = []
for entry in Path('/sys/class/hidraw').glob('hidraw*'):
    try:
        target = (entry/'device').resolve(strict=True)
        if not str(target).startswith('/sys/devices/virtual/misc/uhid/'):
            continue
        fields = (entry/'device'/'uevent').read_text().splitlines()
        if 'HID_ID=0003:000028DE:000012FF' in fields and 'HID_NAME=Legion Go S Controller' in fields:
            paths.append('/dev/'+entry.name)
    except OSError:
        continue
if len(paths) != 1:
    raise SystemExit(f'Expected exactly one matching virtual Go S HID, found {len(paths)}')
fd = os.open(paths[0], os.O_RDONLY | os.O_NONBLOCK | os.O_CLOEXEC)
try:
    writer = csv.writer(sys.stdout)
    writer.writerow(['elapsed_s','increment','ax','ay','az','gx','gy','gz'])
    sys.stdout.flush()
    start = time.monotonic()
    prior = None
    while time.monotonic()-start < args.seconds:
        if not select.select([fd],[],[],0.1)[0]:
            continue
        try:
            data = os.read(fd,65)
        except BlockingIOError:
            continue
        if len(data)!=64:
            continue
        version, typ, length, index=struct.unpack_from('<HBBI',data)
        if (version,typ,length)!=(1,9,64) or index==prior:
            continue
        axes=struct.unpack_from('<6h',data,24)
        if not any(axes):
            continue
        writer.writerow([round(time.monotonic()-start,6),index,*axes])
        prior=index
finally:
    os.close(fd)
