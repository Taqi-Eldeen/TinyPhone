#!/usr/bin/env python3
"""Compare the phone's flash with the backup file. Only reads. Prints addresses of differences, never the contents.
   check_backup.py [seconds to wait] ; leaves the phone ready for run.py"""
import os, struct, sys, time
from phone import Phone, PAYLOAD, HERE
want = open(os.path.join(HERE, "..", "backup", "phone-backup-4MB.bin"), "rb").read()
print("waiting for the phone...", flush=True)
p = Phone(wait=int(sys.argv[1]) if len(sys.argv) > 1 else 120)
p.load(0x70008000, open(PAYLOAD, "rb").read()); p.jump(0x70008000); p.echo(b"\xFE")
# the flash only shows up in memory after this switch: 3 = at 0x10000000 (left by run.py), 2 = at 0
if p.r16(0xA0510000) & 3 != 3: p.w16(0xA0510000, 2)
base = {2: 0, 3: 0x10000000}[p.r16(0xA0510000) & 3]
def read(a, n): return struct.pack(f"<{n // 4}I", *p.r32(base + a, n // 4))
if read(0, 8) != b"SF_BOOT\0": raise SystemExit("the flash is not visible, nothing compared")
N = 0x400; end = time.time() + 25; bad = []; done = 0
spots = [0x322C00, 0x3B1400, 0x3CC000, 0x352000, 0x300000, 0x3FFC00] + [i * 0x10000 + s for s in range(0x400, 0x10000, 0x2C00) for i in list(range(48, 64)) + list(range(48))]
for a in spots:
    if time.time() > end: break
    done += 1
    if read(a, N) != want[a:a + N]: bad.append(a)
print(f"compared {done} of {len(spots)} samples of {N} bytes; different: {len(bad)}", " ".join(map(hex, bad[:40])), flush=True)
