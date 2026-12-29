#!/usr/bin/env python3
"""Talk to the MT6260 boot ROM / mtk_dump payload over USB. RAM and registers only: no flash commands."""
import os, sys, time, struct
import usb.core, usb.util, libusb_package

HERE = os.path.dirname(os.path.abspath(__file__))
PAYLOAD = os.path.join(HERE, "..", "mediatek_flash", "payload", "payload.bin")
FLASH_CTRL = range(0xA0140000, 0xA0150000)   # refuse to touch the flash controller

class Phone:
    def __init__(s, wait=0):
        be = libusb_package.get_libusb1_backend(); end = time.time() + wait
        while True:
            s.d = usb.core.find(backend=be, idVendor=0x0E8D, idProduct=0x0003)
            if s.d is not None:
                try:
                    if s.d.is_kernel_driver_active(0): s.d.detach_kernel_driver(0)
                    usb.util.claim_interface(s.d, 0); s.handshake(); break
                except (usb.core.USBError, IOError): usb.util.dispose_resources(s.d)   # no permission yet, or hung
            if time.time() > end: raise SystemExit("phone not found in boot mode, or not answering")
            time.sleep(0.02)
        s.w16(0xA0030000, 0x2200)                    # watchdog off
    def handshake(s):
        s.buf = b""
        for b in (0xA0, 0x0A, 0x50, 0x05):
            s.tx(bytes([b])); r = s.rx(1, 300)[0]
            if r == b == 0xA0:                       # helper already running: drop late echoes
                try:
                    while True: s.d.read(0x81, 512, 300)
                except usb.core.USBTimeoutError: break
            if r != b ^ 0xFF: raise IOError("handshake failed")
    def tx(s, b): s.d.write(1, b, 2000)
    def rx(s, n, t=2000):
        while len(s.buf) < n: s.buf += bytes(s.d.read(0x81, 512, t))
        r, s.buf = s.buf[:n], s.buf[n:]; return r
    def echo(s, b):
        s.tx(b); r = s.rx(len(b))
        if r != b: raise IOError(f"echo {r.hex()} != {b.hex()}")
    def st(s):
        v = struct.unpack(">H", s.rx(2))[0]
        if v >= 0xFF: raise IOError(f"status {v:#x}")
    def _hdr(s, c, a, n): s.echo(bytes([c])); s.echo(struct.pack(">I", a)); s.echo(struct.pack(">I", n)); s.st()
    def r32(s, a, n=1):
        s._hdr(0xD1, a, n); v = struct.unpack(f">{n}I", s.rx(4*n)); s.st(); return v if n > 1 else v[0]
    def r16(s, a): s._hdr(0xD0, a, 1); v = struct.unpack(">H", s.rx(2))[0]; s.st(); return v
    def _w(s, c, a, v, f):
        if a in FLASH_CTRL: raise ValueError("flash controller is off limits")
        s._hdr(c, a, 1); s.echo(struct.pack(f, v)); s.st()
    def w32(s, a, v): s._w(0xD4, a, v, ">I")
    def w16(s, a, v): s._w(0xD2, a, v, ">H")
    def load(s, addr, data):
        data += b"\0" * (-len(data) % 4)
        s.echo(b"\xD7"); [s.echo(struct.pack(">I", v)) for v in (addr, len(data), 0)]; s.st()
        for i in range(0, len(data), 1024): s.tx(data[i:i+1024])
        s.rx(2); s.st()
    def jump(s, addr): s.echo(b"\xD5"); s.echo(struct.pack(">I", addr)); s.st()
