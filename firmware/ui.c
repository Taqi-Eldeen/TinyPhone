/* TinyPhone's look and apps. Included by main.c, which has the hardware part. */
#define INK  RGB(14, 17, 27)
#define CREAM RGB(244, 240, 230)
static u8 lite;                            /* 1 = light theme */
static const u16 theme[5][2] = {{INK, RGB(247, 246, 242)}, {RGB(31, 36, 52), RGB(227, 226, 222)}, {RGB(52, 59, 80), RGB(196, 196, 196)}, {CREAM, RGB(26, 28, 38)}, {RGB(146, 152, 172), RGB(98, 102, 118)}};
#define BG   theme[0][lite]
#define SURF theme[1][lite]
#define LINE theme[2][lite]
#define FG   theme[3][lite]
#define DIM  theme[4][lite]
#define ON   (lite ? 0xFFFF : INK)         /* writing on an accent colour */
#define RED  RGB(240, 84, 84)
#define GRN  RGB(112, 214, 138)
#define YEL  RGB(255, 196, 64)
#define BLU  RGB(92, 160, 255)
#define PUR  RGB(178, 132, 255)
#define TEA  RGB(72, 206, 200)
#define PNK  RGB(255, 128, 168)
#define ORG  RGB(255, 146, 66)
#define WALL 0x10000                       /* as a background: let the landscape show through */

/* ---- things that survive loading a new build, and the time given by the PC (run.py) ---- */
typedef struct { u32 magic, date, secs, kmagic; u8 bright, accent; u16 snake, blocks; u8 theme, text, wall, clock, place, ink, date_on, h12, bat, key, colours; } keep_t;
static keep_t *const keep = (keep_t *)0x7000CFC0;   /* fw.ld and start.s leave the top of RAM free for it */
static const u16 accents[2][5] = {{YEL, TEA, PNK, BLU, GRN}, {RGB(190, 100, 0), RGB(0, 124, 122), RGB(200, 44, 100), RGB(30, 92, 210), RGB(20, 126, 62)}};
#define ACC accents[lite][keep->accent]

/* ---- time ---- */
static u32 year = 2026, month = 1, day = 1, secs, uptime, timer_left, ringing, alarm_at = 7 * 60, alarm_on;
static u32 month_days(u32 y, u32 m) { return m == 2 ? 28 + !(y & 3) : 30 + ((m + (m >> 3)) & 1); }   /* right until 2100 */
static u32 weekday(u32 y, u32 m, u32 d) {  /* 0 = Monday */
	static const u8 k[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
	y -= m < 3; return (y + y / 4 - y / 100 + y / 400 + k[m - 1] + d + 6) % 7;
}
static u32 last_tick;
static void tick(void) {
	while (now_us() - last_tick >= 1000000) {
		last_tick += 1000000; uptime++;
		if (timer_left && !--timer_left) ringing = 60;
		if (alarm_on && secs + 1 == alarm_at * 60) ringing = 120;
		if (++secs >= 86400) {
			secs = 0;
			if (++day > month_days(year, month)) { day = 1; if (++month > 12) { month = 1; year++; } }
		}
	}
}

/* ---- keys, with the light dimming when idle and the timer ringing ---- */
static u32 torch_on, awake_us;
static u32 key_pressed(void) {             /* a key once per press, else NONE */
	static u32 last = NONE, t; static u8 light = 9;
	u32 k, idle, want;
	flush(); k = key_down();
	tick();
	if (ringing) {                         /* flash everything until a key is pressed */
		want = now_us() >> 18 & 1; if (light != want) { light = want; backlight(want ? 7 : 1); torch(want); }
		awake_us = now_us();
		if (k == NONE) { last = k; return NONE; }
		ringing = 0; last = k; t = now_us(); light = 9; torch(torch_on);
	}
	idle = now_us() - awake_us;
	want = idle > 90000000 ? 0 : idle > 30000000 ? 1 : keep->bright;
	if (light != want) { light = want; backlight(want); }
	if (k == last) { t = now_us(); if (k != NONE) awake_us = t; else if (idle > 600000000) awake_us = t - 120000000; return NONE; }
	if (now_us() - t < 15000) return NONE;   /* ignore contact bounce */
	last = k; t = now_us();
	if (k != NONE) { awake_us = t; if (!want) return NONE; }   /* the first press only wakes a dark screen */
	return k;
}
static u32 key_wait(void) { u32 k; do k = key_pressed(); while (k == NONE); return k; }
static int is_back(u32 k) { return k == K_RSK || k == K_END; }
static int is_ok(u32 k) { return k == K_OK || k == K_LSK; }

/* ---- drawing ---- */
static u32 mix(u32 a, u32 b, u32 t, u32 of) {   /* a..b, t of `of`, mixed as light so edges look even */
	u32 s = of - t;
	return inv5[(lin5[a >> 11] * s + lin5[b >> 11] * t) / of] << 11 | inv6[(lin6[a >> 5 & 63] * s + lin6[b >> 5 & 63] * t) / of] << 5 | inv5[(lin5[a & 31] * s + lin5[b & 31] * t) / of];
}
static u32 tone(u32 c) { return lite ? mix(c, 0, 1, 2) : c; }   /* a bright colour, dark enough to read on the light theme */

static u32 scene;                          /* wallpaper now on the home screen; WALLS = plain */
#define WALLS (sizeof walls / sizeof *walls)
#define KEEP 0x20000                       /* as a background: what is on the screen now */
static u32 under(u32 bg, u32 x, u32 y) { return bg == WALL ? (scene < WALLS ? walls[scene][y * W + x] : INK) : bg == KEEP ? fb[y * W + x] : bg; }
static void wall_box(u32 x, u32 y, u32 w, u32 h) { u32 i, j; window(x, y, w, h); for (j = y; j < y + h; j++) for (i = x; i < x + w; i++) px(under(WALL, i, j)); }

/* a cell of cw x ch with a w x h picture of 4-bit alpha at gx, gy in it */
static void cell2(u32 x, u32 y, u32 cw, u32 ch, u32 gx, u32 gy, u32 w, u32 h, const u8 *b, u32 fg, u32 bg) {
	u32 i, j, n, a, p[16];
	if (bg < WALL) for (i = 0; i < 16; i++) p[i] = mix(bg, fg, i, 15);
	window(x, y, cw, ch);
	for (j = 0; j < ch; j++) for (i = 0; i < cw; i++) {
		a = 0;
		if (i - gx < w && j - gy < h) { n = (j - gy) * w + i - gx; a = b[n >> 1] >> (n & 1 ? 0 : 4) & 15; }
		if (bg < WALL) px(p[a]); else px(a ? mix(under(bg, x + i, y + j), fg, a, 15) : under(bg, x + i, y + j));
	}
}
typedef struct { const glyph_t *g; const u16 *b; u8 first, h; } font_t;
static const font_t ui = {ui_g, ui_b, 32, UI_H}, mid = {mid_g, mid_b, 45, MID_H}, big = {big_g, big_b, 48, BIG_H}, thin = {thin_g, thin_b, 48, THIN_H}, huge = {huge_g, huge_b, 48, HUGE_H};
/* One letter. Every dot has three strips (red, green, blue); mode 1 and 2 give each strip its own coverage. */
static void letter(u32 x, u32 y, u32 h, const glyph_t *g, const u16 *b, u32 fg, u32 bg) {
	u32 i, j, v, c, ar, ag, ab, w = g->adv, mode = keep->text, fr = lin5[fg >> 11], fgr = lin6[fg >> 5 & 63], fb_ = lin5[fg & 31];
	window(x, y, w, h);
	for (j = 0; j < h; j++) for (i = 0; i < w; i++) {
		c = bg < WALL ? bg : under(bg, x + i, y + j);
		if (i - g->x < g->w && j - g->y < g->h && (v = b[(j - g->y) * g->w + i - g->x])) {
			ar = v >> 10; ag = v >> 5 & 31; ab = v & 31;
			if (!mode) ar = ab = ag; else if (mode == 2) { v = ar; ar = ab; ab = v; }
			ar += ar >> 4; ag += ag >> 4; ab += ab >> 4;       /* 0..32 */
			c = inv5[(lin5[c >> 11] * (32 - ar) + fr * ar) >> 5] << 11 | inv6[(lin6[c >> 5 & 63] * (32 - ag) + fgr * ag) >> 5] << 5 | inv5[(lin5[c & 31] * (32 - ab) + fb_ * ab) >> 5];
		}
		px(c);
	}
}
static u32 width(const font_t *f, const char *s) { u32 w = 0; for (; *s; s++) w += f->g[(u8)*s - f->first].adv; return w; }
static u32 say(const font_t *f, u32 x, u32 y, const char *s, u32 fg, u32 bg) {
	for (; *s; s++) {
		const glyph_t *g = &f->g[(u8)*s - f->first];
		if (x + g->adv > W) break;
		letter(x, y, f->h, g, f->b + g->off, fg, bg); x += g->adv;
	}
	return x;
}
static void fill(u32 x, u32 y, u32 w, u32 h, u32 bg) { if (!w) return; if (bg == WALL) wall_box(x, y, w, h); else box(x, y, w, h, bg); }
/* a full-width line of text without flicker; align 0 left, 1 centre, 2 right */
static void line(const font_t *f, u32 x, u32 y, u32 w, const char *s, u32 fg, u32 bg, u32 align) {
	u32 n = width(f, s), l;
	if (n > w) n = w;
	l = (w - n) * align / 2;
	fill(x, y, l, f->h, bg); n = say(f, x + l, y, s, fg, bg); if (n < x + w) fill(n, y, x + w - n, f->h, bg);
}
static void label(u32 x, u32 y, u32 w, const char *s, u32 fg, u32 bg, u32 align) { line(&ui, x, y, w, s, fg, bg, align); }
static void round_box(u32 x, u32 y, u32 w, u32 h, u32 c, u32 bg) {
	u32 j, i, cx, cy, n, a;
	window(x, y, w, h);
	for (j = 0; j < h; j++) for (i = 0; i < w; i++) {
		cx = i < 6 ? i : w - 1 - i; cy = j < 6 ? j : h - 1 - j; a = 15;
		if (cx < 6 && cy < 6) { n = cy * 6 + cx; a = corner[n >> 1] >> (n & 1 ? 0 : 4) & 15; }
		px(a == 15 ? c : mix(under(bg, x + i, y + j), c, a, 15));
	}
}

/* text building */
static char *num(char *e, u32 v, u32 digits) {  /* writes backwards, ending at e */
	do { *--e = '0' + v % 10; v /= 10; if (digits) digits--; } while (v || digits);
	return e;
}
static char *put(char *d, const char *s) { while (*s) *d++ = *s++; *d = 0; return d; }
static char *putn(char *d, u32 v, u32 digits) { char b[12]; b[11] = 0; return put(d, num(b + 11, v, digits)); }
static char *hhmm(char *b, u32 a, u32 c) { char *e = putn(b, a, 2); *e++ = ':'; putn(e, c, 2); return b; }

static char *clock_text(char *b, u32 min) {   /* 17:05, or 5:05 PM */
	u32 h = min / 60; char *e;
	if (!keep->h12) return hhmm(b, h, min % 60);
	e = putn(b, (h + 11) % 12 + 1, 1); *e++ = ':'; put(putn(e, min % 60, 2), h > 11 ? " PM" : " AM"); return b;
}

/* battery icon with its level */
static u32 bat_mv;
static u32 battery_percent(void) {
	static const u16 mv[] = {3300, 3600, 3700, 3800, 3950, 4150}; static const u8 pc_[] = {0, 10, 25, 50, 75, 100}; u32 i;
	static u32 at = ~0u;
	if (at != uptime / 10) { at = uptime / 10; bat_mv = battery_mv(); }
	if (bat_mv <= mv[0]) return 0;
	for (i = 1; i < 6; i++) if (bat_mv < mv[i]) return pc_[i - 1] + (bat_mv - mv[i - 1]) * (pc_[i] - pc_[i - 1]) / (mv[i] - mv[i - 1]);
	return 100;
}
static void battery(u32 y, u32 fg, u32 bg) {
	u32 p = battery_percent(), n = (p * 12 + 50) / 100;
	box(106, y, 16, 9, fg); box(122, y + 3, 2, 3, fg); fill(107, y + 1, 14, 7, bg);
	if (n) box(108, y + 2, n, 5, p < 15 ? RED : fg);
}

static void soft(const char *l, const char *r) { box(0, 144, W, 16, SURF); say(&ui, 5, 145, l, FG, SURF); say(&ui, W - 5 - width(&ui, r), 145, r, FG, SURF); }
static void set_theme(void) { u32 h = secs / 3600; lite = keep->theme == 1 || (keep->theme == 2 && h >= 7 && h < 19); }
static void screen(const char *title, const char *ok) {
	set_theme();
	box(0, 0, W, 18, SURF); box(0, 18, W, 126, BG);
	say(&ui, 6, 3, title, ACC, SURF); battery(5, FG, SURF); soft(ok ? ok : "", ok ? "Back" : "");
}

/* From here on the code lives in the big memory: slower, but there is plenty. */
#pragma clang section text=".cold" rodata=".cold.ro"

/* ---- games ---- */
static u32 rnd(void) { static u32 s = 1; s ^= now_us() << 1; s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s = s ? s : 1; }
static int game_over(u32 score, u16 *best) {     /* 1 = play again */
	char b[24]; u32 k, record = score > *best;
	if (record) *best = score;
	round_box(10, 48, 108, 68, CREAM, KEEP);
	label(16, 55, 96, record ? "New record!" : "Game over", record ? RGB(20, 130, 70) : RGB(190, 40, 40), CREAM, 1);
	b[11] = 0; line(&mid, 16, 71, 96, num(b + 11, score, 1), INK, CREAM, 1);
	putn(put(b, "Best "), *best, 1); label(16, 96, 96, b, RGB(90, 94, 110), CREAM, 1);
	soft("Again", "Back");
	do { k = key_wait(); if (is_back(k)) return 0; } while (!is_ok(k) && k != 5);
	return 1;
}

#define GW 16
#define GH 17
#define GN (GW * GH)
static union { u16 body[GN]; struct { u8 at[180], shown[180]; } b; } g;    /* the games share this */
static u32 ground(u32 p) { return (p ^ p >> 4) & 1 ? (lite ? RGB(236, 238, 226) : RGB(24, 30, 42)) : lite ? RGB(226, 230, 216) : RGB(20, 25, 36); }
static void tile(u32 p, u32 c) { cell2((p & 15) * 8, 24 + (p >> 4) * 8, 8, 8, 0, 0, 8, 8, dot8, c, ground(p)); }
static void link(u32 p, u32 q) {           /* joins two neighbouring body squares */
	u32 a = p < q ? p : q, x = (a & 15) * 8, y = 24 + (a >> 4) * 8;
	if (p - q == 1 || q - p == 1) box(x + 4, y, 8, 8, GRN); else box(x, y + 4, 8, 8, GRN);
}
static int on_snake(u32 p, u32 head, u32 len) { while (len--) if (g.body[(head + GN - len) % GN] == p) return 1; return 0; }
static void game_bar(const char *name, u32 score) {
	char b[8]; const font_t *f = score > 9999 ? &ui : &mid; b[7] = 0; set_theme(); box(0, 0, W, 24, SURF); say(&ui, 6, 6, name, ACC, SURF);
	line(f, 60, 12 - f->h / 2, 63, num(b + 7, score, 1), FG, SURF, 2);
}
static void snake(void) {
	do {
		u32 head = 3, len = 4, dir = K_RIGHT, next = dir, food = 9 * 16 + 11, i, k, p, t, x, y, step;
		game_bar("Snake", 0);
		for (i = 0; i < GN; i++) tile(i, ground(i));
		for (i = 0; i < 4; i++) { tile(g.body[i] = 5 * 16 + 3 + i, i == 3 ? FG : GRN); if (i && i < 3) link(g.body[i - 1], g.body[i]); }
		tile(food, RED);
		for (;;) {
			step = len < 40 ? 190000 - len * 3000 : 70000;
			for (t = now_us(); now_us() - t < step;) {
				k = key_pressed();
				if (is_back(k)) return;
				if (k == 2) k = K_UP; if (k == 8) k = K_DOWN; if (k == 4) k = K_LEFT; if (k == 6) k = K_RIGHT;
				/* no turning straight back: up/down = 14/15, left/right = 16/17 */
				if (k >= K_UP && k <= K_RIGHT && (k ^ 1) != dir) next = k;
			}
			dir = next; p = g.body[head]; x = p & 15; y = p >> 4;
			if (dir == K_UP) y--; if (dir == K_DOWN) y++; if (dir == K_LEFT) x--; if (dir == K_RIGHT) x++;
			p = y * 16 + x;
			/* the tail square is moving away, so it is free to enter */
			if (x >= GW || y >= GH || on_snake(p, head, len - 1)) break;
			if (p == food) { len++; game_bar("Snake", len - 4); if (len == GN) break; }
			else {                         /* rub out the tail and round off the new one */
				i = g.body[(head + GN + 1 - len) % GN]; tile(i, ground(i));
				i = g.body[(head + GN + 2 - len) % GN]; tile(i, GRN); link(i, g.body[(head + GN + 3 - len) % GN]);
			}
			tile(g.body[head], GRN); link(g.body[(head + GN - 1) % GN], g.body[head]); head = (head + 1) % GN; g.body[head] = p; tile(p, FG);
			if (p == food) { do food = rnd() % GN; while (on_snake(food, head, len)); tile(food, RED); }
		}
		i = len - 4;
		if (!game_over(i, &keep->snake)) return;
	} while (1);
}

/* falling blocks: 10 x 18 squares of 7 pixels */
static const u16 shapes[7][4] = {   /* 4x4 bits, top row first */
	{0x0F00, 0x2222, 0x00F0, 0x4444}, {0x8E00, 0x6440, 0x0E20, 0x44C0}, {0x2E00, 0x4460, 0x0E80, 0xC440}, {0x6600, 0x6600, 0x6600, 0x6600},
	{0x6C00, 0x4620, 0x06C0, 0x8C40}, {0x4E00, 0x4640, 0x0E40, 0x4C40}, {0xC600, 0x2640, 0x0C60, 0x4C80}};
static const u16 colours[] = {0, TEA, BLU, ORG, YEL, GRN, PUR, RED};
static u32 colour(u32 i) { return i ? colours[i] : SURF; }
static int fits(u32 s, int x, int y) {
	u32 i; for (i = 0; i < 16; i++) if (s >> (15 - i) & 1) {
		int a = x + (int)(i & 3), b = y + (int)(i >> 2);
		if (a < 0 || a > 9 || b > 17 || (b >= 0 && g.b.at[b * 10 + a])) return 0;
	}
	return 1;
}
static void square(u32 x, u32 y, u32 c) {
	u32 i, hi = c == SURF ? c : mix(c, 0xFFFF, 1, 3); window(x, y, 7, 7);
	for (i = 0; i < 49; i++) px(i % 7 == 6 || i > 41 ? BG : i < 7 || i % 7 == 0 ? hi : c);
}
static void stamp(u32 s, int x, int y, u32 v) { u32 i; for (i = 0; i < 16; i++) if (s >> (15 - i) & 1 && y + (int)(i >> 2) >= 0) g.b.at[(y + (int)(i >> 2)) * 10 + x + (int)(i & 3)] = v; }
static void blocks(void) {
	static const u8 pts[] = {0, 1, 3, 5, 8};
	do {
		u32 i, j, k, t, n, r, next = rnd() % 7, score = 0, lines = 0, kind; int x, y; char b[8];
		set_theme(); for (i = 0; i < 180; i++) { g.b.at[i] = 0; g.b.shown[i] = 0xFF; }
		box(0, 0, W, H, BG); box(76, 0, 52, H, SURF);
		label(82, 8, 40, "Next", DIM, SURF, 0); label(82, 62, 40, "Score", DIM, SURF, 0); label(82, 104, 40, "Lines", DIM, SURF, 0);
		for (;;) {
			kind = next; next = rnd() % 7; r = 0; x = 3; y = -1;
			for (i = 0; i < 8; i++) square(88 + (i & 3) * 7, 28 + (i >> 2) * 7, shapes[next][0] >> (15 - i) & 1 ? colours[next + 1] : SURF);
			b[7] = 0; line(&mid, 82, 77, 44, num(b + 7, score, 1), FG, SURF, 0); line(&mid, 82, 119, 44, num(b + 7, lines, 1), FG, SURF, 0);
			if (!fits(shapes[kind][0], x, y)) break;
			for (n = 0; !n;) {             /* n = landed */
				stamp(shapes[kind][r], x, y, kind + 1);
				for (i = 0; i < 180; i++) if (g.b.at[i] != g.b.shown[i]) { g.b.shown[i] = g.b.at[i]; square(3 + i % 10 * 7, 17 + i / 10 * 7, colour(g.b.at[i])); }
				stamp(shapes[kind][r], x, y, 0);
				k = NONE; j = lines / 10; j = j > 8 ? 80000 : 620000 - j * 65000;
				for (t = now_us(); now_us() - t < j && k == NONE;) {
					k = key_pressed();
					if (key_down() == K_DOWN || key_down() == 8) j = 50000;   /* hold to drop faster */
				}
				if (is_back(k)) return;
				if ((k == K_LEFT || k == 4) && fits(shapes[kind][r], x - 1, y)) x--;
				else if ((k == K_RIGHT || k == 6) && fits(shapes[kind][r], x + 1, y)) x++;
				else if (k == K_UP || k == 2 || k == 5 || k == K_OK) {
					i = (r + 1) & 3;       /* turn; next to a wall, step aside */
					if (fits(shapes[kind][i], x, y)) r = i;
					else if (fits(shapes[kind][i], x - 1, y)) { r = i; x--; } else if (fits(shapes[kind][i], x + 1, y)) { r = i; x++; }
				} else if (k == 0) { while (fits(shapes[kind][r], x, y + 1)) y++; n = 1; }
				else if (k == NONE || k == K_DOWN || k == 8) { if (fits(shapes[kind][r], x, y + 1)) y++; else n = 1; }
			}
			stamp(shapes[kind][r], x, y, kind + 1);
			for (n = 0, j = 0; j < 18; j++) {
				for (i = 0; i < 10 && g.b.at[j * 10 + i]; i++);
				if (i < 10) continue;
				n++; for (i = j * 10 + 9; i > 9; i--) g.b.at[i] = g.b.at[i - 10];
				for (i = 0; i < 10; i++) g.b.at[i] = 0;
			}
			lines += n; score += pts[n] * (lines / 10 + 1);
		}
		i = score;
		if (!game_over(i, &keep->blocks)) return;
	} while (1);
}

/* ---- tools ---- */
static void torch_app(void) {
	u32 k = NONE;
	screen("Torch", "On/Off");
	do {
		if (k == NONE || is_ok(k) || k == 5) {
			if (k != NONE) torch(torch_on = !torch_on);
			round_box(38, 40, 52, 52, torch_on ? YEL : SURF, BG); cell2(54, 56, 20, 20, 0, 0, 20, 20, icons[8], torch_on ? INK : DIM, torch_on ? YEL : SURF);
			label(0, 104, W, torch_on ? "On" : "Off", torch_on ? tone(YEL) : DIM, BG, 1);
		}
		k = key_wait();
	} while (!is_back(k));
}

static u32 sw_run, sw_ms, sw_t;            /* the stopwatch keeps going when you leave it */
static void stopwatch(void) {
	u32 k, d, now, shown = ~0u; char b[8];
	screen("Stopwatch", sw_run ? "Stop" : "Start"); label(0, 104, W, "0 = reset", DIM, BG, 1);
	for (;;) {
		k = key_pressed();
		if (is_back(k)) return;
		now = now_us();
		if (is_ok(k) || k == 5) { if (sw_run) sw_ms += (now - sw_t) / 1000; sw_run = !sw_run; sw_t = now; soft(sw_run ? "Stop" : "Start", "Back"); }
		if (k == 0) { sw_ms = 0; sw_t = now; }
		if (sw_run && now - sw_t > 1000000000) { sw_ms += 1000000; sw_t += 1000000000; }   /* before the timer wraps */
		d = (sw_ms + (sw_run ? (now - sw_t) / 1000 : 0)) / 100;
		if (d != shown) {
			if (shown == ~0u || d / 10 != shown / 10) line(&big, 0, 44, W, hhmm(b, d / 600 % 100, d / 10 % 60), FG, BG, 1);
			shown = d; b[0] = '.'; b[1] = '0' + d % 10; b[2] = 0; line(&mid, 44, 78, 40, b, ACC, BG, 1);
		}
	}
}

/* asks for up to n digits; returns the number, or ~0 when cancelled */
static u32 first_digit = NONE;            /* a digit that was already pressed */
static u32 enter(const char *title, const char *hint, u32 n) {
	u32 v = 0, c = 0, k = NONE; char b[12];
	if (first_digit < 10) { v = first_digit; c = 1; first_digit = NONE; }
	screen(title, "OK"); label(0, 96, W, hint, DIM, BG, 1);
	for (;;) {
		if (k != K_OK) { round_box(14, 54, 100, 32, SURF, BG); if (c) { b[11] = 0; line(&mid, 20, 60, 88, num(b + 11, v, c), FG, SURF, 1); } }
		k = key_wait();
		if (k < 10 && c < n) { v = v * 10 + k; c++; }
		else if (is_back(k)) { if (!c) return ~0u; v /= 10; c--; }
		else if (is_ok(k) && c) return v;
	}
}
/* a time of day in minutes, or ~0 */
static u32 enter_time(const char *title) {
	u32 v = enter(title, keep->h12 ? "Like 0730" : "Hours, minutes: 1830", 4), h = v / 100, k;
	if (v >= 2400 || v % 100 > 59) return ~0u;
	if (keep->h12 && h && h < 13) {
		screen(title, "AM"); soft("AM", "PM"); label(0, 60, W, "Morning or", FG, BG, 1); label(0, 76, W, "afternoon?", FG, BG, 1);
		do { k = key_wait(); if (k == K_END) return ~0u; } while (!is_ok(k) && k != K_RSK);
		h = h % 12 + (k == K_RSK ? 12 : 0);
	}
	return h * 60 + v % 100;
}
static void timer(void) {
	u32 k, v, shown = ~0u; char b[8];
	if (!timer_left) { v = enter("Timer", "Minutes, then OK", 2); if (v == ~0u || !v) return; timer_left = v * 60; }
	screen("Timer", "Stop"); label(0, 104, W, "Runs in background", DIM, BG, 1);
	for (;;) {
		k = key_pressed();
		if (is_back(k)) return;
		if (is_ok(k)) { timer_left = 0; return; }
		if (timer_left != shown) { shown = timer_left; line(&big, 0, 48, W, hhmm(b, shown / 60, shown % 60), shown ? FG : RED, BG, 1); if (!shown) label(0, 104, W, "Time is up!", RED, BG, 1); }
		if (!timer_left && !ringing) return;
	}
}

/* calculator: numbers are thousandths in 64 bits; ARM code because Thumb has no long multiply */
typedef long long s64; typedef unsigned long long u64;
#define ARM __attribute__((target("arm"), noinline))
#define LIMIT 1000000000000ull             /* 999 999 999.999 */
ARM static u64 div64(u64 a, u64 b) {
	u64 q = 0, r = 0; int i;
	for (i = 0; i < 64; i++) { r = r << 1 | a >> 63; a <<= 1; q <<= 1; if (r >= b) { r -= b; q |= 1; } }
	return q;
}
ARM static int calc_op(s64 *a, s64 b, u32 op) {   /* 0 = cannot do it */
	u64 x = *a < 0 ? -*a : *a, y = b < 0 ? -b : b, r, whole; int neg = (*a < 0) ^ (b < 0);
	if (op == K_UP) *a += b; else if (op == K_DOWN) *a -= b;
	else {
		if (op == K_LEFT) {
			whole = div64(y, 1000);
			if (x && whole > div64(LIMIT, x)) return 0;
			r = x * whole + div64(x * (y - whole * 1000) + 500, 1000);
		} else { if (!y) return 0; r = div64(x * 1000 + (y >> 1), y); }
		*a = neg ? -(s64)r : (s64)r;
	}
	return *a < (s64)LIMIT && *a > -(s64)LIMIT;
}
ARM static void calc_text(char *b, s64 v, int frac) {   /* frac < 0: as many decimals as needed */
	u64 x = v < 0 ? -v : v, w = div64(x, 1000); u32 f = x - w * 1000, i; char *d = b;
	if (v < 0) *d++ = '-';
	d = putn(d, w, 1);
	if (frac < 0) for (frac = f ? 3 : 0, i = f; frac && i % 10 == 0; i /= 10) frac--;
	if (frac > 0) { *d++ = '.'; putn(d, f, 3); d[frac] = 0; }
}
ARM static s64 calc_digit(s64 v, u32 k, int *frac) {
	static const u8 scale[] = {0, 100, 10, 1};
	if (*frac < 0) { v = v * 10 + k * 1000; return v; }
	if (*frac < 3) { ++*frac; v += k * scale[*frac]; }
	return v;
}
static void calculator(void) {
	static const struct { u8 key, x, y; char s[2]; } ops[] = {{K_UP, 53, 66, "+"}, {K_LEFT, 27, 90, "x"}, {K_OK, 53, 90, "="}, {K_RIGHT, 79, 90, "/"}, {K_DOWN, 53, 114, "-"}};
	s64 acc = 0, cur = 0; u32 op = 0, k = NONE, typed = 0, bad = 0, i, last = 99; int frac = -1; char b[24];
	screen("Calculator", "=");
	label(2, 121, 48, "* = dot", DIM, BG, 0);
	for (;;) {
		calc_text(b, typed ? cur : acc, typed ? (frac < 0 ? 0 : frac) : -1);
		if (typed && !frac) { char *e = b; while (*e) e++; put(e, "."); }
		box(0, 24, W, 34, SURF);
		if (bad) label(0, 34, W - 8, "Cannot do that", RED, SURF, 2);
		else line(width(&mid, b) > 116 ? &ui : &mid, 4, 31, W - 12, b, FG, SURF, 2);
		if (op != last) for (last = op, i = 0; i < 5; i++) {
			u32 on = op && ops[i].key == op;
			round_box(ops[i].x, ops[i].y, 22, 20, on ? ACC : i == 2 ? LINE : SURF, BG); label(ops[i].x + 4, ops[i].y + 3, 14, ops[i].s, on ? ON : FG, on ? ACC : i == 2 ? LINE : SURF, 1);
		}
		soft("=", typed || op || acc ? "Clear" : "Back");
		k = key_wait();
		if (k == K_END) return;
		if (k == K_RSK) { if (!typed && !op && !acc) return; acc = cur = 0; op = typed = bad = 0; frac = -1; continue; }
		if (bad) continue;
		if (k < 10 && (typed ? cur < (s64)LIMIT / 10 || frac >= 0 : 1)) { if (!typed) { cur = 0; frac = -1; typed = 1; } cur = calc_digit(cur, k, &frac); }
		if (k == K_STAR) { if (!typed) { cur = 0; frac = -1; typed = 1; } if (frac < 0) frac = 0; }
		if (is_ok(k) || (k >= K_UP && k <= K_RIGHT)) {
			if (typed) { if (op) bad = !calc_op(&acc, cur, op); else acc = cur; typed = 0; }
			op = is_ok(k) ? 0 : k;
		}
	}
}

static const char mon[12][4] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
static void calendar(void) {
	u32 y = year, m = month, k, i, x, c, n; char b[12];
	screen("Calendar", "Today");
	for (;;) {
		putn(put(put(b, mon[m - 1]), " "), y, 4); label(0, 23, W, b, FG, BG, 1); say(&ui, 8, 23, "<", ACC, BG); say(&ui, 112, 23, ">", ACC, BG);
		for (i = 0; i < 7; i++) { b[0] = "MTWTFSS"[i]; b[1] = 0; label(1 + i * 18, 40, 18, b, i > 4 ? ACC : DIM, BG, 1); }
		x = weekday(y, m, 1); n = month_days(y, m);
		for (i = 0; i < 42; i++) {
			u32 d = i - x + 1, now = d == day && m == month && y == year, px_ = 1 + i % 7 * 18, py = 55 + i / 7 * 15;
			c = now ? ACC : BG; if (py > 129) break;
			if (now) round_box(px_, py - 1, 18, 15, c, BG); else box(px_, py - 1, 18, 15, BG);
			if (d - 1 < n) { b[11] = 0; label(px_ + 1, py, 16, num(b + 11, d, 1), now ? ON : i % 7 > 4 ? ACC : FG, c, 1); }
		}
		box(0, 130, W, 13, BG);
		if (x + n > 35) for (i = 35; i < x + n; i++) { b[11] = 0; label(1 + (i - 35) * 18, 130, 18, num(b + 11, i - x + 1, 1), FG, BG, 1); }
		do {
			k = key_wait(); if (is_back(k)) return;
			if (is_ok(k)) { y = year; m = month; }
			if (k == K_LEFT || k == 4) { if (!--m) { m = 12; y--; } }
			if (k == K_RIGHT || k == 6) { if (++m > 12) { m = 1; y++; } }
			if ((k == K_UP || k == 2)) y--; if (k == K_DOWN || k == 8) y++;
		} while (k == NONE);
		if (y < 2001) y = 2001; if (y > 2099) y = 2099;
	}
}

static const char *const names[] = {"0", "1", "2", "3", "4", "5", "6", "7", "8", "9", "*", "#", "?", "?",
	"Up", "Down", "Left", "Right", "OK", "?", "Left menu", "Right menu", "Call", "End"};
static void keytest(void) {
	u32 k, t = now_us();
	screen("Key test", 0); label(0, 122, W, "Hold any key to leave", DIM, BG, 1);
	while (key_down() != NONE) key_pressed();      /* let go of the key that opened this */
	for (;;) {
		k = key_pressed();
		if (k != NONE) { t = now_us(); round_box(14, 56, 100, 34, SURF, BG); if (k < 24) label(18, 66, 92, names[k], ACC, SURF, 1); }
		if (key_down() == NONE) t = now_us();
		if (now_us() - t > 1200000) return;
	}
}

static u32 leave;                          /* set to hand the phone back to the PC */
static void text_style(void) {             /* the same words three ways, to pick by eye */
	static const char *const names3[] = {"Soft", "Fine A", "Fine B"}; u32 i, k, was = keep->text, sel = was;
	screen("Text", "Use");
	label(0, 124, W, "Pick the clearest", DIM, BG, 1);
	for (;;) {
		for (i = 0; i < 3; i++) {
			u32 y = 22 + i * 34, c = i == sel ? ACC : SURF;
			keep->text = i; round_box(4, y, 120, 31, c, BG); say(&ui, 10, y + 2, names3[i], i == sel ? ON : DIM, c); say(&ui, 10, y + 16, "Hello 1234", i == sel ? ON : FG, c); say(&mid, 86, y + 6, "28", i == sel ? ON : FG, c);
		}
		keep->text = sel; k = key_wait();
		if (is_back(k)) { keep->text = was; return; } if (is_ok(k)) return;
		if (k == K_UP || k == 2) sel = (sel + 2) % 3; if (k == K_DOWN || k == 8) sel = (sel + 1) % 3;
	}
}
static void fix_colours(void) {
	static const char *const n3[] = {"Red", "Green", "Blue", "White", "Black"}; static const u16 c[] = {0xF800, 0x07E0, 0x001F, 0xFFFF, 0}; u32 i, k;
	screen("Colours", "Done"); label(0, 113, W, "Do names and", DIM, BG, 1); label(0, 127, W, "colours match?  < >", DIM, BG, 1);
	for (i = 0; i < 5; i++) { label(10, 24 + i * 17, 44, n3[i], FG, BG, 0); box(56, 22 + i * 17, 62, 16, LINE); box(57, 23 + i * 17, 60, 14, c[i]); }
	for (;;) {
		k = key_wait(); if (is_back(k) || is_ok(k)) return;
		if (k == K_RIGHT || k == 6) keep->colours++; else if (k == K_LEFT || k == 4) keep->colours--; else continue;
		keep->colours &= 3; panel_colours(keep->colours); window(0, 0, W, H);
	}
}
static void customise(void);
static void settings(void) {
	static const char *const rows[] = {"Theme", "Brightness", "Colour", "Text", "Home screen", "Set time", "Set date", "Fix colours", "Key test", "PC link", "Restart"}, *const themes[] = {"Dark", "Light", "Auto"};
	u32 sel = 0, top = 0, k, i, v, all = 1;
	for (;;) {
		if (all) screen("Settings", "Select");
		all = 0; if (sel < top) top = sel; if (sel > top + 6) top = sel - 6;
		for (i = top; i < top + 7; i++) {
			u32 on = i == sel, c = on ? ACC : BG, y = 21 + (i - top) * 17, ink = on ? ON : FG;
			box(0, y, W, 17, c); say(&ui, 8, y + 2, rows[i], ink, c);
			if (i == 0) label(80, y + 2, 38, themes[keep->theme], on ? ON : DIM, c, 2);
			if (i == 1) for (v = 0; v < 7; v++) box(84 + v * 5, y + 11 - v, 4, v + 3, v < keep->bright ? (on ? ON : ACC) : on ? mix(ACC, ON, 1, 4) : LINE);
			if (i == 2) for (v = 0; v < 5; v++) { if (v == keep->accent) round_box(76 + v * 9, y + 2, 12, 12, ink, c); cell2(78 + v * 9, y + 4, 8, 8, 0, 0, 8, 8, dot8, accents[lite][v], v == keep->accent ? ink : c); }
		}
		box(124, 21, 2, 119, BG); box(124, 21 + top * 11, 2, 75, LINE);
		k = key_wait();
		if (is_back(k)) return;
		if (k == K_UP || k == 2) sel = sel ? sel - 1 : 10;
		if (k == K_DOWN || k == 8) sel = sel == 10 ? 0 : sel + 1;
		v = k == K_RIGHT || k == 6 || is_ok(k) ? 1 : k == K_LEFT || k == 4 ? 2 : 0;
		if (!v) continue;
		if (sel == 0) { keep->theme = (keep->theme + v) % 3; all = 1; continue; }
		if (sel == 1) { if (v == 2) { if (keep->bright > 1) keep->bright--; } else keep->bright = keep->bright < 7 ? keep->bright + 1 : is_ok(k) ? 1 : 7; continue; }
		if (sel == 2) { keep->accent = (keep->accent + (v == 2 ? 4 : 1)) % 5; all = 1; continue; }
		if (!is_ok(k)) continue;
		all = 1;
		if (sel == 3) text_style();
		if (sel == 4) customise();
		if (sel == 5) { v = enter_time("Set time"); if (v != ~0u) secs = v * 60; }
		if (sel == 6) {
			v = enter("Set date", "Day month year: 311226", 6); i = v / 100 % 100;
			if (v != ~0u && i - 1 < 12 && v / 10000 - 1 < month_days(2000 + v % 100, i) && v % 100) { day = v / 10000; month = i; year = 2000 + v % 100; }
		}
		if (sel == 7) fix_colours();
		if (sel == 8) keytest();
		if (sel == 9 && pc) { leave = 1; return; }
		if (sel == 10) { R32(0xA003001C) = 0x1209; for (;;); }   /* back to the stock system */
	}
}

static void about(void) {
	static const char *const rows[] = {"Battery", "Voltage", "Chip", "Screen", "Up for", "Runs in"}; u32 i, k = 0, shown = ~0u; char b[16], *e;
	screen("TinyPhone", "");
	for (i = 0; i < 6; i++) label(6, 28 + i * 18, 60, rows[i], DIM, BG, 0);
	do {
		if (shown == uptime) continue;
		shown = uptime;
		put(putn(b, battery_percent(), 1), "%"); label(62, 28, 60, b, FG, BG, 2);
		e = putn(b, bat_mv / 1000, 1); *e++ = '.'; put(putn(e, bat_mv % 1000 / 10, 2), " V"); label(62, 46, 60, b, FG, BG, 2);
		label(62, 64, 60, "MT6260", FG, BG, 2);
		for (i = 0; i < 4; i++) b[i] = "0123456789ABCDEF"[panel_id >> (12 - i * 4) & 15]; b[4] = 0; label(62, 82, 60, b, FG, BG, 2);
		put(putn(b, uptime / 60, 1), " min"); label(62, 100, 60, b, FG, BG, 2);
		label(62, 118, 60, "memory", FG, BG, 2);
	} while (k = key_pressed(), !is_back(k));
}

