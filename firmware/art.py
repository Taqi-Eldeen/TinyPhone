#!/usr/bin/env python3
"""Makes art.h: smooth fonts, icons and shapes as 4-bit alpha, and the landscapes. Needs Pillow and the Cantarell font (SIL Open Font License)."""
import subprocess
from PIL import Image, ImageDraw, ImageFont
def face(family, size, weight):
    p = subprocess.run(["fc-match", "-f", "%{file}", family], capture_output=True, text=True).stdout
    assert family.replace(" ", "") in p, family + " font not found"
    f = ImageFont.truetype(p, size)
    f.set_variation_by_axes([weight if "eight" in str(x["name"]) else min(max(14, x["minimum"]), x["maximum"]) for x in f.get_variation_axes()]); return f
def pack(im):
    px = [(v * 15 + 127) // 255 for v in im.tobytes()]; px += [0] * (len(px) % 2)
    return [px[i] << 4 | px[i+1] for i in range(0, len(px), 2)]
out = ["/* Made by art.py: do not edit */", "#define ART __attribute__((section(\".art\")))   /* lives apart from the code, see fw.ld */", "typedef struct { u16 off; u8 w, h; signed char x; u8 y, adv; } glyph_t;"]
# Letters are drawn 12 times too large and shrunk so that the height of `ref` is exactly `px` rows: straight edges
# then fall on the dot grid. Each dot keeps three coverages (5 bits each): its left, middle and right third,
# each averaged over one dot's width. The middle one alone gives ordinary smooth text.
def font(name, family, weight, ref, px, chars, height, above):
    big = 1200; f = face(family, big, weight); x0, y0, x1, y1 = f.getbbox(ref, anchor="ls"); size = round(12 * px * big / -y0)
    f = face(family, size, weight); bits = []; rows = []
    adv10 = max(f.getlength(d) for d in "0123456789")
    for c in chars:
        bb = f.getbbox(c, anchor="ls") if c != " " else (0, 0, 0, 0); w0 = f.getlength(c); digit = name != "ui" and c.isdigit()
        shift = (adv10 - (bb[2] - bb[0])) / 2 - bb[0] if digit else 0; adv = max(1, round((adv10 if digit else w0) / 12))
        if c == " ": rows.append(f"{{{len(bits)},0,0,0,0,{adv}}}"); continue
        l = int((bb[0] + shift - 4) // 12); r = int(-(-(bb[2] + shift + 4) // 12)); t_ = int(bb[1] // 12); b_ = int(-(-bb[3] // 12))
        if c in "|()[]{}@$": t_, b_ = max(t_, -above), min(b_, height - above)      # may lose a sliver
        w, h = r - l, b_ - t_; assert above + t_ >= 0 and above + b_ <= height, (name, c, t_, b_)
        im = Image.new("L", ((w + 2) * 12, h * 12)); ImageDraw.Draw(im).text((12 - l * 12 + shift, -t_ * 12), c, 255, font=f, anchor="ls")
        third = im.resize(((w + 2) * 3, h), Image.BOX); q = third.load()
        for y in range(h):
            for x in range(w):
                v = [sum(q[(x + 1) * 3 + s + d, y] for d in (-1, 0, 1)) / 3 for s in (0, 1, 2)]
                bits.append(sum(min(31, round(n * 31 / 255)) << 10 - 5 * i for i, n in enumerate(v)))
        rows.append(f"{{{len(bits) - w * h},{w},{h},{l},{above + t_},{adv}}}")
    out.append(f"#define {name.upper()}_H {height}\nART static const glyph_t {name}_g[] = {{{','.join(rows)}}};\nART static const u16 {name}_b[] = {{{','.join(map(str, bits))}}};")
    print(name, "size", round(size / 12, 1), "bytes", 2 * len(bits) + 8 * len(rows), "digit width", round(adv10 / 12))
D = list("0123456789:")
font("ui", "Adwaita Sans", 600, "x", 6, [chr(c) for c in range(32, 127)], 13, 10)
font("mid", "Cantarell", 700, "1", 16, list("-. 0123456789:"), 20, 18)
font("big", "Cantarell", 800, "1", 27, D, 29, 28)
font("thin", "Cantarell", 300, "1", 29, D, 31, 30)
font("huge", "Cantarell", 800, "1", 41, D, 43, 42)
K = 8
def icon(draw):
    im = Image.new("L", (20 * K, 20 * K)); d = ImageDraw.Draw(im)
    s = lambda *a: [v * K for v in a]
    draw(d, s); return pack(im.resize((20, 20), Image.LANCZOS))
def rr(d, s, a, r, f=255): d.rounded_rectangle([v * K - (1 if i > 1 else 0) for i, v in enumerate(a)], r * K, f)
def snake(d, s):
    d.line(s(3, 15.5, 11, 15.5), 255, 4*K); d.line(s(11, 10, 6, 10), 255, 4*K); d.line(s(6, 4.5, 14, 4.5), 255, 4*K)
    d.arc(s(6, 8, 15.5, 17.5), -90, 90, 255, 4*K); d.arc(s(1.5, 2.5, 11, 12), 90, 270, 255, 4*K); d.ellipse(s(12, 1.5, 18.5, 7.5), 255); d.ellipse(s(15, 3, 16.8, 4.8), 0)
def blocks(d, s):
    for x, y in ((7, 2), (7, 7.5), (1.5, 13), (7, 13), (12.5, 13)): rr(d, s, (x, y, x + 5, y + 5), 1)
def torch(d, s):
    d.polygon(s(5, 6, 15, 6, 12.5, 10.5, 7.5, 10.5), 255); rr(d, s, (7.5, 10, 12.5, 19), 1.2); d.rectangle(s(9.3, 12, 10.7, 14.6), 0)
    for a in ((10, .5, 10, 3.8), (4.5, 1.2, 6.2, 4), (15.5, 1.2, 13.8, 4)): d.line(s(*a), 255, int(1.7*K))
def watch(d, s):
    d.ellipse(s(2, 3.5, 18, 19.5), 255); d.ellipse(s(4.2, 5.7, 15.8, 17.3), 0); d.rectangle(s(8, .6, 12, 2.4), 255); d.rectangle(s(9.1, 1, 10.9, 4), 255)
    d.line(s(10, 11.5, 10, 7), 255, 2*K); d.line(s(10, 11.5, 13, 13.2), 255, 2*K)
def timer(d, s):
    rr(d, s, (3.5, 1, 16.5, 3.6), 1); rr(d, s, (3.5, 16.4, 16.5, 19), 1)
    d.polygon(s(5, 3, 15, 3, 15, 5.5, 11.3, 10, 15, 14.5, 15, 17, 5, 17, 5, 14.5, 8.7, 10, 5, 5.5), 255); d.polygon(s(7.3, 5, 12.7, 5, 10, 8), 0)
def calc(d, s):
    rr(d, s, (3, 1, 17, 19), 2); rr(d, s, (5.2, 3.2, 14.8, 7), .6, 0)
    for y in (9, 12.2, 15.4):
        for x in (5.2, 8.8, 12.4): d.rectangle(s(x, y, x + 2.3, y + 1.9), 0)
def cal(d, s):
    rr(d, s, (2, 3, 18, 19), 2); d.rectangle(s(4, 8, 16, 17), 0); d.rectangle(s(5.6, 1, 7.6, 5), 255); d.rectangle(s(12.4, 1, 14.4, 5), 255)
    for x, y in ((8.7, 9.3), (12.3, 9.3), (5.1, 13), (8.7, 13)): d.rectangle(s(x, y, x + 2.4, y + 2.4), 255)
def gear(d, s):
    import math
    for i in range(8):
        a = i * math.pi / 4; c, n = math.cos(a), math.sin(a)
        d.line(s(10, 10, 10 + 9 * c, 10 + 9 * n), 255, int(3.6*K))
    d.ellipse(s(3.4, 3.4, 16.6, 16.6), 255); d.ellipse(s(7.2, 7.2, 12.8, 12.8), 0)
def info(d, s):
    d.ellipse(s(1.5, 1.5, 18.5, 18.5), 255); d.ellipse(s(8.7, 4.6, 11.3, 7.2), 0); rr(d, s, (8.8, 8.6, 11.2, 15.4), .5, 0)
def phone(d, s):
    for i in range(61):
        t = i / 60; x, y = (1-t)**2 * 4 + 2*t*(1-t) * 5 + t*t * 15.6, (1-t)**2 * 4.4 + 2*t*(1-t) * 15 + t*t * 16; r = 1.9; d.ellipse(s(x - r, y - r, x + r, y + r), 255)
    for a in ((4.6, 3.6, 6.2, 6.6), (13.4, 13.8, 16.4, 15.4)):
        for i in range(21):
            x, y = a[0] + (a[2] - a[0]) * i / 20, a[1] + (a[3] - a[1]) * i / 20; d.ellipse(s(x - 2.5, y - 2.5, x + 2.5, y + 2.5), 255)
def n2048(d, s):
    for x, y, f in ((1.5, 1.5, 255), (10.8, 1.5, 130), (1.5, 10.8, 130), (10.8, 10.8, 255)): rr(d, s, (x, y, x + 7.8, y + 7.8), 1.6, f)
def bricks(d, s):
    for x, y in ((1, 2), (7.3, 2), (13.6, 2), (1, 6), (13.6, 6)): rr(d, s, (x, y, x + 5.4, y + 3), .7)
    d.ellipse(s(8, 10, 12, 14), 255); rr(d, s, (5, 16.4, 15, 19), 1.2)
def mine(d, s):
    for a in ((10, 1, 10, 19), (1, 10, 19, 10), (3.8, 3.8, 16.2, 16.2), (16.2, 3.8, 3.8, 16.2)): d.line(s(*a), 255, int(1.8*K))
    d.ellipse(s(4, 4, 16, 16), 255); d.ellipse(s(6.6, 6.4, 9.4, 9.2), 0)
def note(d, s):
    rr(d, s, (3, 1, 17, 19), 2)
    for y, x in ((5, 14), (8.6, 14), (12.2, 10.5)): d.rectangle(s(6, y, x, y + 1.6), 0)
def alarm(d, s):
    d.ellipse(s(1, 1, 7.5, 7.5), 255); d.ellipse(s(12.5, 1, 19, 7.5), 255); d.line(s(5, 16, 3.4, 18.8), 255, 2*K); d.line(s(15, 16, 16.6, 18.8), 255, 2*K)
    d.ellipse(s(2, 2.8, 18, 18.8), 0); d.ellipse(s(2.8, 3.6, 17.2, 18), 255); d.ellipse(s(5, 5.8, 15, 15.8), 0); d.line(s(10, 11, 10, 7.6), 255, int(1.8*K)); d.line(s(10, 11, 12.6, 11), 255, int(1.8*K))
def swap(d, s):
    d.line(s(2, 6.4, 13, 6.4), 255, int(2.4*K)); d.polygon(s(12, 2, 18.6, 6.4, 12, 10.8), 255); d.line(s(7, 13.8, 18, 13.8), 255, int(2.4*K)); d.polygon(s(8, 9.4, 1.4, 13.8, 8, 18.2), 255)
def dice(d, s):
    rr(d, s, (2, 2, 18, 18), 3.4)
    for x, y in ((6.4, 6.4), (13.6, 6.4), (10, 10), (6.4, 13.6), (13.6, 13.6)): d.ellipse(s(x - 1.5, y - 1.5, x + 1.5, y + 1.5), 0)
def brush(d, s):
    d.line(s(17.6, 2.4, 9.6, 10.8), 255, int(3*K)); d.ellipse(s(16.1, .9, 19.1, 3.9), 255); d.ellipse(s(4, 9.6, 11.4, 17), 255); d.polygon(s(1, 18.6, 4.4, 12, 9.6, 16.8), 255)
def todo(d, s):
    for y in (3, 9, 15): rr(d, s, (8.5, y, 19, y + 2.6), 1)
    for y in (4, 10): d.line(s(1.2, y, 3.2, y + 2.4, 6.6, y - 2.2), 255, int(1.7*K), joint="curve")
    rr(d, s, (1.6, 14, 6, 18.4), 1)
def globe(d, s):
    d.ellipse(s(1, 1, 19, 19), 255); d.ellipse(s(2.8, 2.8, 17.2, 17.2), 0); d.ellipse(s(5.8, 1.4, 14.2, 18.6), 255); d.ellipse(s(7.5, 2.8, 12.5, 17.2), 0); d.rectangle(s(2, 9.2, 18, 10.8), 255); d.rectangle(s(9.2, 2, 10.8, 18), 255)
def flag(d, s):
    rr(d, s, (3, 1, 5, 19), 1); d.polygon(s(5, 2, 17.5, 2, 14, 6.5, 17.5, 11, 5, 11), 255)
def siren(d, s):
    d.pieslice(s(4, 5.5, 16, 19.5), 180, 360, 255); rr(d, s, (4, 12, 16, 15), .3); rr(d, s, (2.4, 16, 17.6, 19), 1)
    for a in ((10, .6, 10, 3.6), (2.6, 3.2, 4.8, 5.6), (17.4, 3.2, 15.2, 5.6)): d.line(s(*a), 255, int(1.7*K))
def birdy(d, s):
    d.ellipse(s(3, 4, 16, 17), 255); d.polygon(s(14, 8, 19.4, 10.8, 14, 13), 255); d.ellipse(s(10.4, 7, 13, 9.6), 0); d.pieslice(s(1, 7.6, 9.4, 15), 0, 180, 0); d.pieslice(s(0, 7.4, 8.2, 13.6), 0, 180, 255)
def pongs(d, s):
    rr(d, s, (1.4, 2, 4.2, 11), 1.2); rr(d, s, (15.8, 9, 18.6, 18), 1.2); d.ellipse(s(8.4, 7.4, 12.8, 11.8), 255)
def ox(d, s):
    d.line(s(2, 2.4, 8.4, 8.8), 255, int(2.2*K)); d.line(s(8.4, 2.4, 2, 8.8), 255, int(2.2*K)); d.ellipse(s(10.6, 10.6, 19, 19), 255); d.ellipse(s(12.9, 12.9, 16.7, 16.7), 0)
def cards(d, s):
    rr(d, s, (1.5, 1.5, 12, 14.5), 1.8, 130); rr(d, s, (6.8, 4.5, 19, 19.4), 2.4, 0); rr(d, s, (8, 5.5, 18.5, 18.5), 1.8); d.ellipse(s(11, 9.8, 15.4, 14.2), 0)
def bolt(d, s): d.polygon(s(11.8, .8, 3.4, 11.4, 9, 11.4, 7.6, 19.2, 16.6, 7.8, 10.8, 7.8), 255)
I = [phone, snake, blocks, n2048, bricks, mine, dice, brush, torch, watch, timer, alarm, calc, swap, cal, note, gear, info, todo, globe, flag, siren, birdy, pongs, ox, cards, bolt]
out.append("ART static const u8 icons[][200] = {" + ",".join("{" + ",".join(map(str, icon(f))) + "}" for f in I) + "};")
def shape(name, w, h, draw):
    k = 16; im = Image.new("L", (w * k, h * k)); draw(ImageDraw.Draw(im), k)
    out.append(f"ART static const u8 {name}[] = {{{','.join(map(str, pack(im.resize((w, h), Image.BOX))))}}};")
shape("corner", 6, 6, lambda d, k: d.ellipse((0, 0, 12 * k - 1, 12 * k - 1), 255))
shape("dot8", 8, 8, lambda d, k: d.ellipse((0, 0, 8 * k - 1, 8 * k - 1), 255))
shape("dot6", 6, 6, lambda d, k: d.ellipse((0, 0, 6 * k - 1, 6 * k - 1), 255))
import math, random
from PIL import ImageFilter, ImageChops
k = 6; WW, HH = 128 * k, 160 * k
def grad(stops):
    im = Image.new("RGB", (1, HH))
    for y in range(HH):
        t = y / (HH - 1)
        for (a, ca), (b, cb) in zip(stops, stops[1:]):
            if a <= t <= b: im.putpixel((0, y), tuple(round(ca[i] + (cb[i] - ca[i]) * (t - a) / (b - a)) for i in range(3)))
    return im.resize((WW, HH))
def blob(im, draw, c, blur=0):                     # paint colour c where draw() marks a mask
    m = Image.new("L", (WW, HH)); draw(ImageDraw.Draw(m))
    if blur: m = m.filter(ImageFilter.GaussianBlur(blur * k))
    im.paste(Image.new("RGB", (WW, HH), c), (0, 0), m)
def disc(im, cx, cy, r, c, blur=0, a=255): blob(im, lambda d: d.ellipse([v * k for v in (cx - r, cy - r, cx + r, cy + r)], a), c, blur)
def ridge(im, base, waves, c, c2=None):            # a hill line; c2 = colour towards the bottom
    top = lambda x: base - sum(a * math.sin(x / p * 6.283 + o) for a, p, o in waves)
    m = Image.new("L", (WW, HH)); ImageDraw.Draw(m).polygon([(x, top(x / k) * k) for x in range(WW + 1)] + [(WW, HH), (0, HH)], 255)
    im.paste(grad([(0, c), (max(.01, (base - 8) / 160), c), (1, c2 or c)]), (0, 0), m); return top
def stars(im, n, low, seed):
    r = random.Random(seed)
    for _ in range(n): disc(im, r.uniform(2, 126), r.uniform(2, low), r.choice((.45, .5, .8)), (226, 230, 255), 0, r.randint(110, 255))
def hills(scene):
    sky = (((44, 116, 208), (126, 186, 234), (214, 236, 242)), ((44, 34, 92), (178, 84, 122), (255, 176, 108)), ((7, 9, 28), (22, 28, 66), (58, 62, 118)))[scene]
    cols = (((150, 196, 206), (104, 168, 158), (62, 134, 108), (26, 78, 68)), ((186, 104, 126), (142, 72, 112), (92, 46, 92), (40, 24, 58)), ((44, 52, 98), (32, 40, 80), (22, 28, 58), (12, 15, 34)))[scene]
    im = grad([(0, sky[0]), (.37, sky[1]), (.74, sky[2]), (1, sky[2])])
    if scene == 2:
        stars(im, 46, 92, 4); disc(im, 64, 93, 17, (120, 130, 190), 7, 120)
        def moon(d): d.ellipse([v * k for v in (54, 83, 74, 103)], 255); d.ellipse([v * k for v in (59, 79, 79, 99)], 0)
        blob(im, moon, (246, 242, 220))
    else:
        c = ((255, 247, 214), (255, 226, 160))[scene]; disc(im, 74, 98, 24, c, 9, 130); disc(im, 74, 98, 13, c)
    for c, base, w in zip(cols, (110, 118, 129, 142), (((9, 60, 1), (4, 23, 2)), ((8, 74, 3.6), (3, 31, 0)), ((7, 92, .6), (2, 37, 2)), ((6, 110, 4.4), (1.5, 45, 1)))): ridge(im, base, w, c)
    return im
def aurora():
    im = grad([(0, (5, 10, 30)), (.6, (12, 34, 62)), (1, (24, 60, 84))]); stars(im, 40, 100, 9)
    for c, x0, amp, ph, a in (((40, 230, 150), 40, 26, 0, 120), ((60, 200, 220), 78, 20, 1.6, 100), ((150, 90, 230), 98, 18, 3.2, 90)):
        def curtain(d):
            for i in range(0, 110 * k, 2):
                y = i / k + 4; x = x0 + amp * math.sin(y / 34 + ph); w = 5 + y / 6; d.line((int((x - w) * k), i + 4 * k, int((x + w) * k), i + 4 * k), round(a * math.sin(min(1, y / 112) * math.pi) ** .8), 2)
        blob(im, curtain, c, 5)
    ridge(im, 124, ((8, 50, 1), (4, 19, 0), (2, 9, 2)), (20, 42, 66), (10, 22, 40)); ridge(im, 140, ((6, 70, 3), (2, 21, 1)), (8, 18, 32)); return im
def ocean():
    im = grad([(0, (18, 92, 150)), (.52, (128, 206, 222)), (.56, (226, 240, 226)), (.5601, (30, 132, 156)), (1, (6, 44, 82))]); disc(im, 92, 78, 22, (255, 250, 220), 8, 150); disc(im, 92, 78, 8, (255, 252, 232))
    im.paste(grad([(0, (30, 132, 156)), (.56, (44, 150, 170)), (1, (6, 44, 82))]).crop((0, 90 * k, WW, HH)), (0, 90 * k)); r = random.Random(5)
    for i in range(34): y = 92 + (i / 33) ** 1.5 * 46; w = 2 + (y - 90) / 5 * r.uniform(.5, 1.3); x = 92 + r.uniform(-1, 1) * (3 + (y - 90) / 6); blob(im, lambda d: d.rounded_rectangle([v * k for v in (x - w, y - .4, x + w, y + .5)], 3, 170), (214, 244, 236))
    blob(im, lambda d: (d.polygon([v * k for v in (36, 74, 36, 97, 22, 97)], 255), d.polygon([v * k for v in (38, 78, 38, 97, 48, 97)], 230)), (250, 250, 244)); blob(im, lambda d: d.polygon([v * k for v in (18, 99, 52, 99, 46, 105, 24, 105)], 255), (190, 66, 56))
    ridge(im, 128, ((2.5, 44, 0),), (22, 108, 138), (10, 66, 104)); ridge(im, 141, ((3, 58, 2),), (12, 76, 112), (5, 36, 70)); return im
def city():
    im = grad([(0, (26, 22, 66)), (.45, (112, 60, 132)), (.8, (246, 142, 118)), (1, (250, 170, 120))]); stars(im, 16, 50, 3); disc(im, 30, 92, 17, (255, 214, 170), 0, 235); r = random.Random(11)
    for c, lo, hi, lit in (((132, 74, 130), 74, 100, 0), ((70, 42, 96), 88, 116, .22), ((24, 20, 50), 104, 132, .4)):
        x = -3
        while x < 128:
            w = r.randint(9, 17); y = r.randint(lo, hi); blob(im, lambda d: d.rectangle([v * k for v in (x, y, x + w, 160)], 255), c)
            if r.random() < .3: blob(im, lambda d: d.rectangle([v * k for v in (x + w / 2 - .4, y - 7, x + w / 2 + .4, y)], 255), c)
            for wy in range(y + 3, 142, 5):
                for wx in range(x + 2, x + w - 2, 4):
                    if r.random() < lit: blob(im, lambda d: d.rectangle([v * k for v in (wx, wy, wx + 2, wy + 2)], 255), r.choice(((255, 214, 130), (255, 236, 190))))
            x += w + r.randint(0, 1)
    ridge(im, 144, (), (14, 12, 32)); return im
def desert():
    im = grad([(0, (150, 62, 58)), (.35, (222, 116, 72)), (.7, (252, 200, 128)), (1, (252, 210, 140))]); disc(im, 40, 92, 26, (255, 236, 180), 8, 150); disc(im, 40, 92, 15, (255, 244, 208))
    ridge(im, 112, ((7, 130, 1), (2, 40, 0)), (222, 132, 84), (196, 100, 66)); ridge(im, 124, ((9, 118, 4),), (190, 92, 62), (150, 62, 50)); ridge(im, 143, ((9, 150, .7),), (128, 50, 48), (74, 28, 38)); return im
def space():
    im = grad([(0, (8, 8, 22)), (1, (20, 12, 40))]); disc(im, 20, 40, 40, (70, 40, 130), 16, 120); disc(im, 112, 130, 44, (20, 90, 130), 18, 110); stars(im, 80, 158, 21)
    ring = Image.new("L", (WW, HH)); d = ImageDraw.Draw(ring); d.ellipse([v * k for v in (18, 102, 114, 130)], 210); d.ellipse([v * k for v in (28, 106, 104, 126)], 90); d.ellipse([v * k for v in (33, 108, 99, 124)], 0); ring = ring.rotate(14, Image.BICUBIC, center=(66 * k, 116 * k))
    gold = Image.new("RGB", (WW, HH), (236, 206, 164)); im.paste(gold, (0, 0), ring)
    ball = grad([(0, (246, 176, 120)), (.56, (246, 176, 120)), (.7, (214, 106, 110)), (.86, (92, 44, 104)), (1, (60, 30, 80))]); m = Image.new("L", (WW, HH)); ImageDraw.Draw(m).ellipse([v * k for v in (41, 91, 91, 141)], 255); im.paste(ball, (0, 0), m)
    front = ring.copy(); fd = Image.new("L", (WW, HH)); ImageDraw.Draw(fd).polygon([(0, 132 * k), (WW, 100 * k), (WW, HH), (0, HH)], 255); im.paste(gold, (0, 0), ImageChops.multiply(front, fd)); return im
def waves():
    im = grad([(0, (30, 26, 84)), (.5, (64, 52, 150)), (1, (90, 70, 180))])
    for i, (c, c2) in enumerate((((78, 72, 188), (60, 50, 150)), ((112, 86, 214), (84, 60, 170)), ((170, 98, 214), (120, 70, 180)), ((232, 116, 180), (180, 80, 160)), ((255, 150, 140), (226, 100, 130)), ((255, 190, 120), (240, 130, 110)))):
        ridge(im, 78 + i * 15, ((13 - i, 150 - i * 6, .4 + i * .7), (3, 70, i)), c, c2)
    return im
def forest():
    im = grad([(0, (34, 84, 92)), (.45, (120, 172, 160)), (.75, (214, 226, 196)), (1, (214, 226, 196))]); disc(im, 88, 84, 20, (255, 250, 214), 9, 190); r = random.Random(8)
    for c, base, s, step in (((140, 182, 166), 112, .7, 7), ((84, 140, 126), 124, 1, 9), ((40, 92, 86), 138, 1.35, 12), ((14, 44, 48), 156, 1.8, 17)):
        def trees(d):
            d.rectangle((0, base * k, WW, HH), 255); x = -4
            while x < 134:
                h = r.uniform(20, 30) * s
                for j in range(4): y = base - h + h * j * .22; w = h * (.09 + .055 * j); d.polygon([v * k for v in (x, y, x - w, y + h * .36, x + w, y + h * .36)], 255)
                x += step * r.uniform(.6, 1.1)
        blob(im, trees, c)
    return im
def screen(im):                                    # shrink, then spread the rounding error so the sky has no bands
    im = im.resize((128, 160), Image.LANCZOS); err = [[0.0] * 3 for _ in range(130)]; res = []
    for y in range(160):
        nxt = [[0.0] * 3 for _ in range(130)]; row = im.crop((0, y, 128, y + 1)).tobytes()
        for x in range(128):
            v = 0
            for i, bits in enumerate((5, 6, 5)):
                want = row[x * 3 + i] + err[x][i]; n = (1 << bits) - 1; q = max(0, min(n, round(want * n / 255))); e = want - q * 255 / n
                v = v << bits | q; err[x + 1][i] += e * 7 / 16; nxt[x + 1][i] += e / 16; nxt[x][i] += e * 5 / 16
                if x: nxt[x - 1][i] += e * 3 / 16
            res.append(v)
        err = nxt
    return res
W_ = [hills(0), hills(1), hills(2), aurora(), ocean(), forest(), city(), desert(), space(), waves()]
out.append(f"ART static const u16 walls[{len(W_)}][128 * 160] = {{" + ",".join("{" + ",".join(map(str, screen(w))) + "}" for w in W_) + "};")
G = 1.8                                            # blending in light, not in numbers
lin = lambda bits: ",".join(str(round((i / ((1 << bits) - 1)) ** G * 1023)) for i in range(1 << bits)); inv = lambda bits: ",".join(str(round((i / 1023) ** (1 / G) * ((1 << bits) - 1))) for i in range(1024))
out.append(f"ART static const u16 lin5[] = {{{lin(5)}}}, lin6[] = {{{lin(6)}}};\nART static const u8 inv5[] = {{{inv(5)}}}, inv6[] = {{{inv(6)}}};")
out.append("static const short sine[60] = {" + ",".join(str(round(math.sin(i * math.pi / 30) * 256)) for i in range(60)) + "};")
open("art.h", "w").write("\n".join(out) + "\n")
if __name__ == "__main__" and len(__import__("sys").argv) > 1:
    s = Image.new("RGB", (5 * 262, 2 * 324))
    for i, w in enumerate(W_): s.paste(w.resize((128, 160), Image.LANCZOS).resize((256, 320), Image.NEAREST), (i % 5 * 262, i // 5 * 324))
    s.save(__import__("sys").argv[1])
