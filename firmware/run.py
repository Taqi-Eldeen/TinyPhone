#!/usr/bin/env python3
"""Load tinyphone.bin into the phone's RAM and start it. The phone's flash is not written.
   Phone off, battery in, no keys held: start this, then plug in the USB cable."""
import datetime, os, struct, sys
from phone import Phone, PAYLOAD, HERE
print("waiting for the phone (switched off, then plug it in)...", flush=True)
p = Phone(wait=int(sys.argv[1]) if len(sys.argv) > 1 else 120)
p.load(0x70008000, open(PAYLOAD, "rb").read()); p.jump(0x70008000)   # always: the boot ROM can look like the helper
p.echo(b"\xFE")
read = lambda a, n: b"".join(struct.pack("<256I", *p.r32(a + i, 256)) for i in range(0, n, 1024))
def big_memory():
    """Switch on the phone's 4 MB memory at address 0: the same steps as its own start-up code (backup 0x14d0-0x15f0)."""
    E = 0xA0050000; w = lambda o, v: p.w32(E + o, v); M = 0x1FFFFFFE
    w(0x08, 0x39320D61); w(0x28, p.r32(E + 0x28) | 0x400); w(0x70, 0x401); p.w16(0xA0510000, 2)   # 2: memory at 0x10000000 for now
    if p.r16(0xA0510000) & 3 != 2: raise SystemExit("memory switch did not move, stopping")
    p.r16(M); p.r16(M); p.w16(M, 1); p.w16(M, 0x2B13); p.r16(M); p.r16(M); p.w16(M, 0); p.w16(M, 0x10)
    w(0x08, 0xA0000000); w(0x28, 0xB2024419); w(0x70, p.r32(E + 0x70) | 0x400); p.w16(0xA0510000, 3)
    w(0x88, 0x20004001); w(0x150, 0x5111)
    for o in range(0xC0, 0x118, 8): w(o, 0)
    w(0x130, 0x10001); w(0x138, 0x10001)
    for v, bit in ((0x300F0000, 0x80), (0x700F0000, 0)):
        w(0x90, v)
        for _ in range(200):
            if p.r32(E + 0x90) & 0x80 == bit: break
        else: raise SystemExit("memory timing did not settle, stopping")
    w(0x90, 0x100F0000); w(0x170, 0x5426); w(0x178, 0x5009); w(0x180, 0x5051)
def memory_ok():
    """different values far apart, then random data"""
    if p.r16(0xA0510000) & 3 != 3: return False
    spots = [0x10000, 0x10004, 0x20000, 0x80000, 0xF0000, 0x180000, 0x200000, 0x300000, 0x3F0000]
    for i, a in enumerate(spots): p.w32(a, 0x5AA5C33C ^ i * 0x11111111)
    if any(p.r32(a) != 0x5AA5C33C ^ i * 0x11111111 for i, a in enumerate(spots)): return False
    test = os.urandom(0x4000); p.load(0x10000, test); return read(0x10000, 0x4000) == test
if p.r32(0xA0530000) & 1: raise SystemExit("cache is on: loading code would be unsafe, stopping")
if not memory_ok():
    big_memory()
    if not memory_ok(): raise SystemExit("big memory test failed, not starting")
print("big memory ok", flush=True)
for name, addr in (("art.bin", 0x10000), ("tinyphone.bin", 0x70008400)):
    data = open(os.path.join(HERE, name), "rb").read(); p.load(addr, data)
    if read(addr, len(data) + 1023 & ~1023)[:len(data)] != data: raise SystemExit(f"{name}: upload was damaged, not starting it")
now = datetime.datetime.now()
for i, v in enumerate((0x454D4954, now.year << 16 | now.month << 8 | now.day, now.hour * 3600 + now.minute * 60 + now.second)): p.w32(0x7000CFC0 + i * 4, v)
p.jump(0x70008400)
print("started; phone reports:", flush=True)
names = ["hello", "stack", "pins ok", "clock ok", "screen id 04", "screen id D3", "screen id DA", "screen ok", "battery mV", "panel used", "done"]
for n in names:
    try: print(f"  {n:13} {struct.unpack('>I', p.rx(4, 5000))[0]:08x}", flush=True)
    except OSError as e: raise SystemExit(f"stopped before '{n}': {e}")
