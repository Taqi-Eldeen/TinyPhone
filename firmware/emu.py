#!/usr/bin/env python3
"""Self-check: runs tinyphone.bin in an emulator with a fake screen and keypad, asserts, saves pictures.
   Needs unicorn. Usage: emu.py [output folder]"""
import os, struct, sys, zlib
from unicorn import *; from unicorn.arm_const import *
HERE = os.path.dirname(os.path.abspath(__file__)); BASE = 0x70008400
KEYS = {"up": 18, "down": 36, "left": 19, "right": 9, "ok": 27, "lsk": 20, "end": 99, "rsk": 0, "0": 37, "1": 29, "2": 28, "3": 30, "4": 2, "5": 1, "6": 3, "7": 11, "8": 10, "9": 12, "*": 38, "#": 39}
class Phone:
    def __init__(s, panel_id=0x9106, time=(10, 42), date=(2026, 12, 29), keep=None):
        s.us = 0; s.regs = {}; s.fb = bytearray(128*160*2); s.key = None; s.id = panel_id; s.cmd = 0; s.args = []
        s.pos = 0; s.win = (0, 127, 0, 159); s.script = []; s.rebooted = False; s.lcd_reset = True; s.resets = 0; s.returned = False; s.sleep_out = s.on = False
        u = s.u = Uc(UC_ARCH_ARM, UC_MODE_ARM)
        u.mem_map(0x70000000, 0x10000); u.mem_map(0x80000000, 0x1000); u.mem_map(0x20000000, 0x1000)
        u.mem_write(0x70000000, b"\xA5" * 0xD000)
        u.mem_write(BASE, open(HERE + "/tinyphone.bin", "rb").read()); u.mem_map(0, 0x400000); u.mem_write(0, b"\xA5" * 0x400000); u.mem_write(0x10000, open(HERE + "/art.bin", "rb").read())
        u.mem_write(0x7000CFC0, struct.pack("<4I", 0x454D4954, date[0] << 16 | date[1] << 8 | date[2], (time[0] * 60 + time[1]) * 60 + (time[2] if len(time) > 2 else 0), 0))
        if keep:                                    # saved settings, in the order of keep_t
            k = dict(bright=5, accent=0, s1=0, s2=0, s3=0, s4=0, theme=0, text=1, wall=0, clock=0, place=0, ink=0, date_on=1, h12=0, bat=0, key=8, colours=1); assert set(keep) <= set(k); k.update(keep)
            u.mem_write(0x7000CFCC, struct.pack("<I", 0x3445454B) + bytes(k.values()))
        u.mmio_map(0xA0000000, 0x1000000, s.rd, None, s.wr, None)
        u.reg_write(UC_ARM_REG_SP, 0x7000F000); u.reg_write(UC_ARM_REG_LR, 0x20000000); u.reg_write(UC_ARM_REG_R0, 0x20000100)
        u.mem_write(0x20000040, struct.pack("<I", 0xE12FFF1E)); u.mem_write(0x20000100, struct.pack("<16I", *[0x20000040] * 16))   # USB functions that only return
    def rd(s, uc, off, size, _):
        if off == 0x180088:
            s.us += 25
            while s.script and s.us >= s.script[0][0]: s.script.pop(0)[1]()
            return s.us & 0xFFFFFFFF
        if 0xD0004 <= off <= 0xD0014:
            i = (off - 0xD0004) // 4
            return 0xFFFF & ~(1 << (s.key & 15)) if s.key is not None and s.key >> 4 == i else 0xFFFF
        if off == 0x450F90: s.n += 1; return (s.id << 8 >> (8 * (4 - s.n))) & 0xFF if s.cmd == 4 and s.n <= 4 else 0
        if off == 0x700A80: return 0 if s.key == 99 else 0x8000
        if off == 0x790010: return 712                 # battery meter: 3.9 V
        return s.regs.get(off, 0)
    def wr(s, uc, off, size, v, _):
        s.regs[off] = v
        if off in (0x20324, 0x20328) and v == 1 << 4: s.lcd_reset = off == 0x20328; s.resets += 1
        if off in (0x450F80, 0x450F90): assert not s.lcd_reset, "screen is held in reset"
        if off == 0x450F80:
            s.cmd = v; s.args = []; s.n = 0; s.pos = 0
            if v == 0x11: s.sleep_out = True
            if v == 0x29: s.on = True
            if v in (0x20, 0x21): s.inv = v
        elif off == 0x450F90:
            if s.cmd == 0x36: s.dir = v
            if s.cmd == 0x2C:
                x0, x1, y0, y1 = s.win; w = x1 - x0 + 1; p = s.pos // 2
                a = ((y0 + p // w) * 128 + x0 + p % w) * 2 + (s.pos & 1); s.fb[a] = v; s.pos += 1
                assert p < w * (y1 - y0 + 1), "drew past the window"
            else:
                s.args.append(v)
                if len(s.args) == 4 and s.cmd in (0x2A, 0x2B):
                    r = (s.args[1], s.args[3]); assert r[0] <= r[1] < (128 if s.cmd == 0x2A else 160), (hex(s.cmd), r)
                    s.win = r + s.win[2:] if s.cmd == 0x2A else s.win[:2] + r
        elif off == 0x3001C and v == 0x1209: s.rebooted = True; uc.emu_stop()
        assert off not in (0x170140, 0x10104, 0x10108), "changed the USB or CPU clock"
        assert not 0x140000 <= off < 0x150000, "touched the flash controller"
    def at(s, ms, f): s.script.append((ms * 1000, f)); s.script.sort(key=lambda x: x[0])
    def press(s, ms, k, hold=60):
        s.at(ms, lambda: setattr(s, "key", KEYS[k])); s.at(ms + hold, lambda: setattr(s, "key", None))
    def run(s, ms):
        s.at(ms, s.u.emu_stop); s.u.emu_start(BASE if s.us == 0 else s.pc, 0x20000000, timeout=60_000_000)
        s.pc = s.u.reg_read(UC_ARM_REG_PC) | (s.u.reg_read(UC_ARM_REG_CPSR) >> 5 & 1)
        s.returned = s.pc & ~1 == 0x20000000
        assert s.us >= ms * 1000 or s.rebooted or s.returned, f"stopped early at {s.us} us, pc {s.pc:#x}"
    def shot(s, path, k=2):
        raw = b""
        for y in range(160):
            row = b""
            for x in range(128):
                c, = struct.unpack_from(">H", s.fb, (y*128+x)*2)
                row += bytes(((c >> 11) * 255 // 31, (c >> 5 & 63) * 255 // 63, (c & 31) * 255 // 31)) * k
            raw += (b"\0" + row) * k
        ch = lambda t, d: struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d))
        open(path, "wb").write(b"\x89PNG\r\n\x1a\n" + ch(b"IHDR", struct.pack(">IIBBBBB", 128*k, 160*k, 8, 2, 0, 0, 0)) + ch(b"IDAT", zlib.compress(raw)) + ch(b"IEND", b""))
T = 5000
NM = {l.split()[-1]: int(l.split()[0], 16) for l in os.popen(f"llvm-nm '{HERE}/obj/fw.elf'")}; sym = NM.__getitem__; G = sym("g")   # the games' board
def go(job):
    name, steps, end, out, kw = job; p = Phone(**kw); at = T
    for k in steps.split():                         # keys, or a number = wait that many ms
        if k.isdigit() and len(k) > 1: at += int(k)
        elif k.startswith("hold-"): p.press(at, k[5:], 1500); at += 1600
        else: p.press(at, k); at += 130
    if name == "lines":                             # two full rows at the bottom, one block above them
        a = G + 160; p.at(at - 300, lambda: p.u.mem_write(a, b"\1" * 20)); p.at(at - 300, lambda: p.u.mem_write(G + 159, b"\2"))
        p.press(at, "0"); at += 130
    if name == "ring": p.at(at, lambda: p.u.mem_write(sym("timer_left"), b"\2\0\0\0"))   # skip most of the minute
    if name in ("merge", "g2048over"):
        full = b"\1\1\2\2" + bytes(12) if name == "merge" else bytes([0, 2, 3, 4, 3, 4, 5, 6, 5, 6, 7, 8, 7, 8, 9, 10])
        p.at(at - 300, lambda: p.u.mem_write(sym("n"), full))
    p.run(at + end); assert p.u.mem_read(sym("off_screen"), 4) == b"\0" * 4, f"{name} drew off the screen"
    p.n = bytes(p.u.mem_read(sym("n"), 16)); p.m = bytes(p.u.mem_read(sym("m"), 64)); p.store = bytes(p.u.mem_read(sym("store"), 750)); board = bytes(p.u.mem_read(G, 180)); p.board = board; p.shot(f"{out}/{name}.png")
    assert p.regs[0x20C40] >> 20 & 0xFF == 0x22 and p.regs[0x20C50] & 0xF00F == 0x1002, "screen pins not connected"
    ram = bytes(p.u.mem_read(0x7000C900, 0x6C0)); free = len(ram) - len(ram.lstrip(b"\xA5"))
    return name, bytes(p.fb), p, free
def strip(p): p[2].u = None; p[2].script = []; return p
def safe(job): return strip(go(job))
if __name__ == "__main__":
    from multiprocessing import Pool
    out = sys.argv[1] if len(sys.argv) > 1 else HERE + "/obj"; M = "ok 400 "
    N = "ok 400 # 400 "; Q = "ok 400 # 300 # 400 "                          # N: second page of the menu
    jobs = [(n, s, e, out, k) for n, s, e, k in (
        ("home", "", 300, {}), ("dusk", "", 300, {"time": (18, 5)}), ("night", "", 300, {"time": (23, 59)}), ("midnight", "", 3000, {"time": (23, 59, 58), "date": (2027, 12, 31)}),
        ("menu", M + "right down", 300, {}), ("lskmenu", "lsk 400 right down", 300, {}), ("menu2", N, 300, {}), ("phone", M + "1", 300, {}), ("phonego", M + "1 300 ok", 300, {}),
        ("snake", M + "2 900 down", 900, {}), ("snakeover", M + "2 400 up", 3000, {}),
        ("blocks", M + "3 400 left left 0 200 right right 0 200 up 0 200", 500, {}), ("blocksover", M + "3 400" + " 0 150" * 14, 1500, {}), ("lines", M + "3 900", 300, {}),
        ("g2048", M + "4 400 left down left down left down", 300, {}), ("merge", M + "4 400 left", 300, {}), ("g2048over", M + "4 400 left", 1500, {}),
        ("bricks", M + "5 400 ok", 1500, {}), ("bricksover", M + "5 400 right right right ok 3500 ok 3500 ok 3500", 1200, {}), ("mines", M + "6 400 ok", 400, {}), ("minesflag", M + "6 400 ok 200 right right right *", 400, {}),
        ("dice", M + "7 1500 ok", 1500, {}), ("paint", M + "8 400 2 ok down down right right 5 down", 400, {}),
        ("torch", M + "9 300 ok", 300, {}), ("stopwatch", N + "1 400 ok 3370 ok", 400, {}), ("timer", N + "2 300 2 5 ok", 1500, {}), ("ring", N + "2 300 1 ok 600", 2500, {}),
        ("alarm", N + "3 400 1 200 0 4 3 ok 200 ok", 500, {}), ("alarmring", N + "3 400 1 200 0 4 3 ok 200 ok 200 rsk 200 rsk", 3000, {"time": (10, 42, 50)}),
        ("calc", N + "4 300 1 2 * 5 left 4 ok", 400, {}), ("calc2", N + "4 300 1 right 3 ok down 1 ok", 400, {}), ("calc3", N + "4 300 9 right 0 ok", 400, {}), ("calcop", N + "4 300 7 up", 300, {}),
        ("convert", N + "5 300 ok 200 1 0 ok", 400, {}), ("convertf", N + "5 300 left 200 ok 200 1 4 ok", 400, {}), ("calendar", N + "6", 500, {}), ("aug26", N + "6 300 left left left left", 500, {}),
        ("notes", N + "7", 400, {}), ("edit", N + "7 300 ok 300 4 4 1000 4 4 4 1000 0 1000 8 1000 3 3 1000 7 7 7 7 1000 8", 400, {}), ("notesaved", N + "7 300 ok 300 4 4 1000 4 4 4 ok", 400, {}),
        ("settings", N + "8 300 down left left down right", 400, {}), ("settime", N + "8 300 down down down down down ok 200 0 7 1 5 ok 200 rsk 200 rsk 200 rsk", 500, {}),
        ("about", N + "9", 600, {}), ("theme", N + "8 300 ok", 400, {}), ("custom", N + "8 300 down down down down ok 400 right down right", 500, {}), ("customback", N + "8 300 down down down down ok 400 right right down right right 200 ok 200 rsk 200 rsk", 600, {}), ("textpick", N + "8 300 down down down ok", 500, {}),
        ("menu3", Q, 300, {}), ("fix", N + "8 300 up up up up ok", 300, {}), ("fix2", N + "8 300 up up up up ok 200 right right", 300, {}), ("ampm", N + "8 300 down down down down down ok 200 0 7 1 5 ok", 300, {}), ("h24", "", 300, {"keep": {"h12": 0}, "time": (17, 5)}), ("pm", "", 300, {"time": (17, 5)}),
        ("todo", Q + "1 300 ok 300 8 1000 6 6 6 ok 300 * down", 400, {}), ("world", Q + "2 300" + " down 60" * 10 + " ok 100" + " up 60" * 6, 400, {}), ("days", Q + "3 300 ok 300 0 1 0 1 2 7 ok", 400, {}), ("sos", Q + "4", 300, {}),
        ("bird", Q + "5 400 ok 500 ok 400 ok", 300, {}), ("birdover", Q + "5 400 ok", 4000, {}), ("pong", Q + "6 400", 1500, {}), ("pongover", Q + "6 400", 26000, {}), ("noughts", Q + "7 400 1 200 9 200 2", 300, {}), ("noughtsover", Q + "7 400 1 200 2 200 3 200 4 200 5 200 6 200 7 200 8 200 9", 300, {}),
        ("pairs", Q + "8 400 ok 200 right ok", 300, {}), ("reflex", Q + "9 400 ok", 4500, {}), ("Lmenu3", Q, 300, {"keep": {"theme": 1}}), ("Lnoughts", Q + "7 400 1 200 9", 300, {"keep": {"theme": 1}}),
        ("autoday", M + "1", 300, {"keep": {"theme": 2}}), ("autonight", M + "1", 300, {"keep": {"theme": 2}, "time": (22, 0)}), ("shortcut", "rsk", 500, {"keep": {"key": 14}}),
        *[(f"L{n}", s, 500, {"keep": {"theme": 1, "accent": i % 5}}) for i, (n, s) in enumerate({"menu": M + "right", "menu2": N, "snake": M + "2 900 down", "over": M + "2 400 up 2600", "blocks": M + "3 400 0 200", "g2048": M + "4 400 left down", "bricks": M + "5 400 ok 900", "mines": M + "6 400 ok",
            "dice": M + "7 1300", "paint": M + "8", "stop": N + "1", "alarm": N + "3 300 ok", "calc": N + "4 300 7 up", "convert": N + "5", "cal": N + "6", "notes": N + "7", "set": N + "8 300 down down"}.items())],
        *[(f"W{w}", "", 500, {"keep": k}) for w, k in enumerate(({"wall": 1, "clock": 1}, {"wall": 2, "clock": 3}, {"wall": 3, "place": 1, "bat": 1}, {"wall": 4, "clock": 2}, {"wall": 5, "h12": 1}, {"wall": 6, "ink": 1}, {"wall": 7, "clock": 1, "ink": 1, "accent": 2}, {"wall": 8, "clock": 3, "ink": 1}, {"wall": 4, "date_on": 0, "bat": 2, "text": 0}))], ("back", N + "9 400 rsk 200 rsk", 500, {}), ("endkey", N + "9 400 end 200 end", 500, {}),
        ("keytest", N + "8 300 up up up ok 300 5", 300, {}), ("keyend", N + "8 300 up up up ok 300 end", 300, {}), ("keylsk", N + "8 300 up up up ok 300 lsk", 300, {}),
        ("keyexit", N + "8 300 up up up ok 300 hold-5 200 rsk 200 rsk", 500, {}),
        ("st7735", "", 300, {"panel_id": 0x7C89}), ("nextpanel", "#", 900, {}),
        ("star", M + "*", 400, {}), ("homestar", "*", 400, {}), ("pclink", N + "8 300 up up ok", 400, {}), ("restart", N + "8 300 up ok", 300, {}))]
    with Pool(16) as pool: R = {r[0]: r for r in pool.imap_unordered(safe, sorted(jobs, key=lambda j: -j[2]), chunksize=1)}
    fb = lambda n: R[n][1]; dev = lambda n: R[n][2]
    same = ({"fix", "fix2"}, {"calendar", "shortcut"}, {"autonight", "phone"}, {"home", "back", "st7735", "nextpanel", "endkey", "keyexit"}, {"menu", "lskmenu"}, {"star", "homestar", "pclink"})
    for a in R:
        for b in R:
            if a < b and not any({a, b} <= s for s in same) and not {"restart", "phonego"} & {a, b}: assert fb(a) != fb(b), f"{a} and {b} look the same"
    assert fb("autonight") == fb("phone") != fb("autoday"), "automatic theme"
    for s in same: assert len({fb(n) for n in s}) == 1, f"{s} should look the same"
    assert all(dev(n).returned == (n in {"star", "homestar", "pclink"}) for n in R), "PC link must hand the phone back, and nothing else may"
    assert dev("nextpanel").resets > dev("home").resets, "# did not restart the screen"
    b = dev("lines").board; assert b[170:].count(1) < 10 and b[179] == 2 and sum(map(bool, b)) == 5, ("lines not cleared", b.hex())
    assert all(d[2].sleep_out and d[2].on and not d[2].lcd_reset for d in R.values())
    assert dev("torch").regs[0x700C40] == 0x2073 and dev("home").regs[0x700C40] == 0x2000, "torch"
    assert dev("ring").regs[0x700C10] in (0x2073, 0x2013), "timer does not flash the light"
    assert dev("home").regs[0x700C10] == 0x2053 and dev("settings").regs[0x700C10] == 0x2033, "brightness"
    assert (dev("home").inv, dev("home").dir) == (0x20, 208), "colours should not be inverted"
    assert (dev("fix2").inv, dev("fix2").dir) == (0x20, 208 ^ 8), "colour fix 3 = red and blue swapped too"
    assert dev("restart").rebooted and dev("phonego").rebooted, "restart did not reboot"
    assert dev("alarmring").regs[0x700C10] in (0x2073, 0x2013), "alarm does not flash the light"
    v = dev("merge").n; assert v[0] == 2 and v[1] == 3 and sum(map(bool, v)) == 3, ("2048 merged wrongly", v.hex())
    v = dev("mines").m; assert sum(x >> 7 for x in v) == 10 and v[27] & 0xCF == 0x40, "mines placed wrongly"
    for i, x in enumerate(v): assert x & 0x80 or x & 15 == sum(v[j] >> 7 for j in range(64) if j != i and abs(j % 8 - i % 8) < 2 and abs(j // 8 - i // 8) < 2), "wrong mine count"
    assert dev("edit").store[4:].startswith(b"Hi "), dev("edit").store[4:20]; print("note:", dev("edit").store[4:20])
    assert dev("notesaved").store[4:7] == b"Hi\0"
    print("stack never used:", min(r[3] for r in R.values()), "of", 0x6C0, "bytes"); assert min(r[3] for r in R.values()) > 300
    print("all", len(R), "screens passed")
