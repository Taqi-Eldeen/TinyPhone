/* More apps, then the menu and home screen. Included by main.c after ui.c. */
#define GOLD RGB(238, 184, 80)

/* ---- kept while the battery is in: notes and the painting ---- */
#define NOTES 6
#define NLEN 120
static __attribute__((section(".kept"))) struct { u32 magic; char note[NOTES][NLEN + 1]; u8 paint[32 * 30]; u32 magic2; char todo[7][NLEN + 1]; u8 done[7], city, pad[3]; u32 until; } store;

static void phone_app(void) {
	u32 k;
	screen("Phone", "Restart"); cell2(54, 28, 20, 20, 0, 0, 20, 20, icons[0], tone(GRN), BG);
	label(0, 56, W, "Calls and SMS live", FG, BG, 1); label(0, 71, W, "in the original", FG, BG, 1); label(0, 86, W, "system.", FG, BG, 1);
	label(0, 108, W, "Restart to use it?", DIM, BG, 1);
	do { k = key_wait(); if (is_back(k)) return; } while (!is_ok(k));
	R32(0xA003001C) = 0x1209; for (;;);
}

/* ---- 2048 ---- */
static u8 n[16];                           /* power of two in each square */
static u32 best48;
static void n_square(u32 i) {
	static const u16 c[] = {0, RGB(238, 228, 218), RGB(236, 214, 180), RGB(244, 178, 122), RGB(246, 146, 98), RGB(246, 118, 94), RGB(238, 86, 60), GOLD, GOLD, RGB(234, 172, 50), RGB(230, 160, 30), GRN};
	u32 x = 2 + (i & 3) * 31, y = 26 + (i >> 2) * 33, v = n[i], bg = v ? c[v > 11 ? 11 : v] : SURF; char b[8]; const font_t *f = v < 7 ? &mid : &ui;
	round_box(x, y, 30, 32, bg, BG);
	if (v) { b[7] = 0; line(f, x + 1, y + (32 - f->h) / 2, 28, num(b + 7, 1 << v, 1), v < 3 ? RGB(110, 100, 92) : CREAM, bg, 1); }
}
static void n_add(void) { u32 i; do i = rnd() & 15; while (n[i]); n[i] = rnd() % 10 ? 1 : 2; }
static u32 n_move(u32 k, u32 *score) {     /* slides one way; returns 1 if anything moved */
	u32 r, i, at, moved = 0, start = k == K_LEFT || k == K_UP ? 0 : 3; int d = start ? -1 : 1, a = k == K_UP || k == K_DOWN ? 4 : 1, across = 5 - a;
	for (r = 0; r < 4; r++) {
		u8 out[4] = {0, 0, 0, 0}, joined = 0;
		for (at = i = 0; i < 4; i++) {
			u32 v = n[r * across + (start + d * (int)i) * a];
			if (!v) continue;
			if (at && out[at - 1] == v && !joined) { out[at - 1]++; *score += 2 << v; joined = 1; } else { out[at++] = v; joined = 0; }
		}
		for (i = 0; i < 4; i++) { u8 *p = &n[r * across + (start + d * (int)i) * a]; moved |= *p != out[i]; *p = out[i]; }
	}
	return moved;
}
static u32 n_stuck(void) { u32 i; for (i = 0; i < 16; i++) if (!n[i] || ((i & 3) < 3 && n[i] == n[i + 1]) || (i < 12 && n[i] == n[i + 4])) return 0; return 1; }
static void g2048(void) {
	u16 top;
	do {
		u32 i, k, score = 0;
		for (i = 0; i < 16; i++) n[i] = 0;
		n_add(); n_add(); box(0, 24, W, 136, BG); game_bar("2048", 0);
		for (i = 0; i < 16; i++) n_square(i);
		while (!n_stuck()) {
			k = key_wait(); if (is_back(k)) return;
			if (k == 2) k = K_UP; if (k == 8) k = K_DOWN; if (k == 4) k = K_LEFT; if (k == 6) k = K_RIGHT;
			if (k < K_UP || k > K_RIGHT || !n_move(k, &score)) continue;
			n_add(); game_bar("2048", score); for (i = 0; i < 16; i++) n_square(i);
		}
		wait_ms(600); top = best48; i = game_over(score > 65535 ? 65535 : score, &top); best48 = top;
		if (!i) return;
	} while (1);
}

/* ---- bricks: positions are in 1/16 pixel ---- */
static void bricks(void) {
	static const u16 rowc[] = {RED, ORG, YEL, GRN, BLU}; static u16 best; u8 wall[40];
	do {
		u32 i, k, score = 0, lives = 3, left = 0, level = 0, t = 0; int x = 0, y = 0, dx = 0, dy = 0, pad = 50, held = 1, ox, oy;
		for (;;) {
			if (!left) {
				level++; left = 40; held = 1; box(0, 24, W, 136, BG); game_bar("Bricks", score);
				for (i = 0; i < 40; i++) { wall[i] = 1; box(1 + i % 8 * 16, 32 + i / 8 * 8, 14, 6, rowc[i / 8]); }
			}
			box(0, 150, W, 5, BG); box(pad, 150, 28, 5, FG);
			for (i = 0; i < 3; i++) cell2(48 + i * 8, 9, 6, 6, 0, 0, 6, 6, dot6, i < lives ? RED : LINE, SURF);
			while (now_us() - t < 14000);
			t = now_us(); k = key_pressed(); if (is_back(k)) return;
			i = key_down(); if ((i == K_LEFT || i == 4) && pad > 0) pad -= 2; if ((i == K_RIGHT || i == 6) && pad < W - 28) pad += 2;
			ox = x >> 4; oy = y >> 4;
			if (held) {
				x = (pad + 11) << 4; y = 143 << 4;
				if (k == K_OK || k == 5 || k == K_UP || k == 2) { held = 0; dx = rnd() & 1 ? 12 : -12; dy = -18 - (int)(level > 6 ? 6 : level) * 2; }
			} else {
				x += dx; y += dy;
				if (x < 0) { x = 0; dx = -dx; } if (x > (W - 6) << 4) { x = (W - 6) << 4; dx = -dx; }
				if (y < 24 << 4) { y = 24 << 4; dy = -dy; }
				if (dy > 0 && y >= 144 << 4 && y < 150 << 4 && (x >> 4) + 6 > pad && (x >> 4) < pad + 28) { dy = -dy; y = 144 << 4; dx = ((x >> 4) + 3 - pad - 14) * 2; if (!dx) dx = 2; }
				if (y >= 153 << 4) { box(ox, oy, 6, 160 - oy < 6 ? 160 - oy : 6, BG); ox = x >> 4; oy = 143; held = 1; if (!--lives) break; continue; }
				for (i = 0; i < 4; i++) {  /* a corner of the ball in a brick? */
					u32 cx = (x >> 4) + (i & 1) * 5, cy = (y >> 4) + (i >> 1) * 5 - 32, b = cy / 8 * 8 + cx / 16;
					if (cy < 40 && wall[b]) { wall[b] = 0; left--; score += 5 - cy / 8; box(1 + b % 8 * 16, 32 + b / 8 * 8, 14, 6, BG); dy = -dy; game_bar("Bricks", score); break; }
				}
			}
			if (oy >= 24) box(ox, oy, 6, 6, BG);
			cell2(x >> 4, y >> 4, 6, 6, 0, 0, 6, 6, dot6, YEL, BG);
		}
		if (!game_over(score, &best)) return;
	} while (1);
}

/* ---- mines: 8 x 8, 10 mines ---- */
static u8 m[64];                           /* bit 7 mine, 6 open, 5 flag, 3:0 number */
static void m_square(u32 i, u32 on, u32 show) {
	static const u16 c[] = {0, BLU, GRN, RED, PUR, ORG, TEA, PNK, YEL};
	u32 x = 4 + (i & 7) * 15, y = 26 + (i >> 3) * 15, v = m[i], open = v & 0x40 || (show && v & 0x80), bg = open ? (v & 0x80 ? RED : BG) : LINE; char b[2];
	box(x, y, 15, 15, on ? ACC : BG); box(x + 1 + on, y + 1 + on, 13 - on * 2, 13 - on * 2, bg);
	if (open && v & 0x80) cell2(x + 4, y + 4, 6, 6, 0, 0, 6, 6, dot6, INK, bg);
	else if (open && v & 15) { b[0] = '0' + (v & 15); b[1] = 0; label(x + 3, y + 1, 9, b, tone(c[v & 15]), bg, 1); }
	else if (!open && v & 0x20) cell2(x + 4, y + 4, 6, 6, 0, 0, 6, 6, dot6, RED, bg);
}
static u32 near(u32 i, u32 j) { u32 a = (i & 7) - (j & 7) + 1, b = (i >> 3) - (j >> 3) + 1; return i != j && a < 3 && b < 3; }
static void mines(void) {
	u32 i, j, k, was, at, open, first, more; char b[16];
	do {
		for (i = 0; i < 64; i++) m[i] = 0;
		at = 27; open = 0; first = 1; box(0, 0, W, H, BG); game_bar("Mines", 10); label(0, 147, W, "OK open  * flag", DIM, BG, 1);
		for (i = 0; i < 64; i++) m_square(i, i == at, 0);
		for (;;) {
			k = key_wait(); if (is_back(k)) return;
			was = at;
			if (k == K_LEFT || k == 4) at = (at & 56) | ((at + 7) & 7); if (k == K_RIGHT || k == 6) at = (at & 56) | ((at + 1) & 7);
			if (k == K_UP || k == 2) at = (at + 56) & 63; if (k == K_DOWN || k == 8) at = (at + 8) & 63;
			if ((k == K_STAR || k == K_HASH) && !(m[at] & 0x40)) {
				m[at] ^= 0x20; for (more = 10, i = 0; i < 64; i++) if (m[i] & 0x20 && more) more--; game_bar("Mines", more);
			}
			if ((k == K_OK || k == 5 || k == K_LSK) && !(m[at] & 0x60)) {
				if (first) {               /* mines are placed after the first move, never next to it */
					for (first = i = 0; i < 10;) { u32 p = rnd() & 63; if (!(m[p] & 0x80) && p != at && !near(p, at)) { m[p] |= 0x80; i++; } }
					for (i = 0; i < 64; i++) for (j = 0; j < 64; j++) if (near(i, j) && m[j] & 0x80) m[i]++;
				}
				m[at] |= 0x40;
				if (m[at] & 0x80) break;
				do for (more = i = 0; i < 64; i++) if ((m[i] & 0xCF) == 0x40)       /* open around empty squares */
					for (j = 0; j < 64; j++) if (near(i, j) && !(m[j] & 0x40)) { m[j] = (m[j] & 0x8F) | 0x40; more = 1; }
				while (more);
				for (open = i = 0; i < 64; i++) { open += m[i] >> 6 & 1; m_square(i, i == at, 0); }
				if (open == 54) break;
			}
			m_square(was, 0, 0); m_square(at, 1, 0);
		}
		for (i = 0; i < 64; i++) m_square(i, i == at, 1);
		put(b, open == 54 ? "You win!" : "Boom! OK = again"); label(0, 147, W, b, open == 54 ? tone(GRN) : RED, BG, 1);
		do { k = key_wait(); if (is_back(k)) return; } while (!is_ok(k) && k != 5);
	} while (1);
}

/* ---- dice ---- */
static void dice(void) {
	u32 i, j, r, k = K_OK, v[2]; char b[16];
	screen("Dice", "Roll");
	do {
		if (is_ok(k) || k == 5) for (r = 0; r < 7; r++) {
			for (j = 0; j < 2; j++) {
				u32 x = 12 + j * 56, d;
				v[j] = rnd() % 6; round_box(x, 42, 48, 48, lite ? RED : CREAM, BG);
				d = v[j] == 0 ? 0x010 : v[j] == 1 ? 0x101 : v[j] == 2 ? 0x111 : v[j] == 3 ? 0x145 : v[j] == 4 ? 0x155 : 0x16D;   /* 3 x 3 dots */
				for (i = 0; i < 9; i++) if (d >> i & 1) cell2(x + 7 + i % 3 * 13, 49 + i / 3 * 13, 8, 8, 0, 0, 8, 8, dot8, lite ? 0xFFFF : INK, lite ? RED : CREAM);
			}
			putn(put(b, "Total "), v[0] + v[1] + 2, 1); label(0, 108, W, r == 6 ? b : "", ACC, BG, 1); flush(); wait_ms(20 + r * 15);
		}
		k = key_wait();
	} while (!is_back(k));
}

/* ---- paint: 32 x 30 squares ---- */
static const u16 inks[] = {INK, 0xFFFF, RED, ORG, YEL, GRN, TEA, BLU, PUR, PNK};
static void p_square(u32 i, u32 on, u32 ink) { u32 x = (i & 31) * 4, y = 24 + (i >> 5) * 4; box(x, y, 4, 4, inks[store.paint[i]]); if (on) { box(x, y, 4, 4, inks[store.paint[i]] == 0xFFFF ? INK : 0xFFFF); box(x + 1, y + 1, 2, 2, inks[ink]); } }
static void paint(void) {
	static u32 at = 15 * 32 + 16, ink = 1; u32 i, k = NONE, old, down = 0;
	box(0, 0, W, H, BG);
	for (i = 0; i < 960; i++) p_square(i, 0, 0);
	do {
		if (k < 10) ink = k;
		if (is_ok(k)) down = !down;
		if (k == K_STAR) for (i = 0; i < 960; i++) { store.paint[i] = 0; p_square(i, 0, 0); }
		old = at;
		if (k == K_LEFT && at & 31) at--; if (k == K_RIGHT && ~at & 31) at++; if (k == K_UP && at > 31) at -= 32; if (k == K_DOWN && at < 928) at += 32;
		if (down) store.paint[at] = store.paint[old] = ink;
		p_square(old, 0, 0); p_square(at, 1, ink);
		if (k == NONE || k < 10 || is_ok(k) || k == K_STAR) {
			box(0, 0, W, 24, SURF); say(&ui, 6, 6, down ? "Drawing" : "Moving", down ? ACC : DIM, SURF);
			for (i = 0; i < 10; i++) box(62 + i * 6, i == ink ? 5 : 8, 5, i == ink ? 14 : 8, inks[i]);
			label(0, 146, W, "OK pen  0-9 colour", DIM, BG, 1);
		}
		k = key_pressed();                 /* hold an arrow to keep going */
		for (i = now_us(); k == NONE; k = key_pressed()) { u32 h = key_down(); if (h < K_UP || h > K_RIGHT) i = now_us(); else if (now_us() - i > (down ? 260000 : 200000)) { k = h; wait_ms(35); break; } }
		if (k == key_down() && k >= K_UP && k <= K_RIGHT) for (i = now_us(); now_us() - i < 45000 && key_down() == k;);
	} while (!is_back(k));
}

/* ---- alarm ---- */
static void alarm(void) {
	u32 k = NONE, v; char b[8];
	for (;;) {
		if (k == NONE) screen("Alarm", alarm_on ? "Off" : "On");
		k = NONE;
		v = alarm_at / 60; line(&big, 0, 42, W, hhmm(b, keep->h12 ? (v + 11) % 12 + 1 : v, alarm_at % 60), alarm_on ? FG : DIM, BG, 1);
		label(0, 80, W, alarm_on ? (keep->h12 ? (v > 11 ? "PM, on" : "AM, on") : "On") : keep->h12 ? (v > 11 ? "PM, off" : "AM, off") : "Off", alarm_on ? tone(GRN) : DIM, BG, 1); label(0, 104, W, "0-9 = new time", DIM, BG, 1); label(0, 120, W, "Flashes the lights", DIM, BG, 1);
		do k = key_wait(); while (!is_back(k) && !is_ok(k) && k > 9);
		if (is_back(k)) return;
		if (is_ok(k)) alarm_on = !alarm_on;
		else { first_digit = k; v = enter_time("Alarm"); if (v != ~0u) { alarm_at = v; alarm_on = 1; } }
		k = NONE;
	}
}

/* ---- converter: factors in thousandths ---- */
static void convert(void) {
	static const struct { char a[4], b[4]; u16 f; } u[] = {{"km", "mi", 621}, {"mi", "km", 1609}, {"kg", "lb", 2205}, {"lb", "kg", 454}, {"cm", "in", 394}, {"in", "cm", 2540}, {"m", "ft", 3281}, {"ft", "m", 305}, {"L", "gal", 264}, {"gal", "L", 3785}, {"C", "F", 0}, {"F", "C", 1}};
	static u32 sel = 0; u32 k, v = 1, neg, r; char b[20], *e;
	screen("Convert", "Value");
	for (;;) {
		round_box(8, 26, 112, 24, SURF, BG); label(14, 31, 12, "<", ACC, SURF, 0); label(102, 31, 12, ">", ACC, SURF, 2);
		put(put(put(b, u[sel].a), " to "), u[sel].b); label(30, 31, 68, b, FG, SURF, 1);
		e = putn(b, v, 1); *e++ = ' '; put(e, u[sel].a); label(0, 64, W, b, DIM, BG, 1);
		neg = 0;
		if (u[sel].f > 1) r = v * u[sel].f; else if (!u[sel].f) r = v * 1800 + 32000; else { neg = v < 32; r = (neg ? 32 - v : v - 32) * 5000 / 9; }
		r = (r + 5) / 10; e = b; if (neg && r) *e++ = '-'; e = putn(e, r / 100, 1); *e++ = '.'; putn(e, r % 100, 2);
		line(&mid, 4, 84, W - 8, b, ACC, BG, 1); label(0, 110, W, u[sel].b, FG, BG, 1);
		k = key_wait(); if (is_back(k)) return;
		if (k == K_LEFT || k == 4) sel = sel ? sel - 1 : 11; if (k == K_RIGHT || k == 6) sel = sel == 11 ? 0 : sel + 1;
		if (is_ok(k)) { r = enter("Convert", "Type a number", 5); if (r != ~0u) v = r; screen("Convert", "Value"); }
	}
}

/* ---- notes: letters by pressing a number key again and again ---- */
static void wrap(const char *s, u32 y0, u32 rows, u32 caret) {   /* the last rows that fit, broken at spaces */
	u32 starts[NLEN + 2], nr = 0, i = 0, j, w, sp, first; char b[NLEN + 2];
	do {
		starts[nr++] = i; w = 0; sp = 0;
		for (j = i; s[j]; j++) { w += ui_g[(u8)s[j] - 32].adv; if (w > W - 14) break; if (s[j] == ' ') sp = j + 1; }
		if (!s[j]) break;
		i = sp > i ? sp : j;
	} while (1);
	first = nr > rows ? nr - rows : 0; starts[nr] = j;
	for (i = 0; i < rows; i++) {
		b[0] = 0;
		if (first + i < nr) { for (j = 0; starts[first + i] + j < starts[first + i + 1]; j++) b[j] = s[starts[first + i] + j]; b[j] = 0; }
		label(6, y0 + i * 14, W - 6, b, FG, BG, 0);
		if (caret && first + i == nr - 1) { w = width(&ui, b); box(6 + w + 1 < W - 2 ? 6 + w + 1 : W - 2, y0 + i * 14, 1, 12, ACC); }
	}
}
static void edit(char *s) {
	static const char keys[10][10] = {" 0", ".,?!'-1", "abc2", "def3", "ghi4", "jkl5", "mno6", "pqrs7", "tuv8", "wxyz9"};
	u32 len = 0, k, last = NONE, turn = 0, t = 0, up = 1; char c, b[8];
	while (s[len]) len++;
	screen("Note", "Save");
	for (;;) {
		wrap(s, 24, 7, 1); putn(b, NLEN - len, 1);
		box(0, 126, W, 18, BG); say(&ui, 6, 128, up ? "ABC" : "abc", ACC, BG); label(70, 128, 52, b, DIM, BG, 2); soft("Save", len ? "Delete" : "Back");
		do { k = key_pressed(); if (last != NONE && now_us() - t > 900000) { if (last > 1) up = 0; last = NONE; } } while (k == NONE);
		if (k == K_END || is_ok(k)) return;
		if (k == K_HASH) { up = !up; last = NONE; continue; }
		if (k == K_RSK) { if (!len) return; s[--len] = 0; last = NONE; continue; }
		if (k > 9) continue;
		if (k == last) { turn++; if (!keys[k][turn]) turn = 0; } else { if (len == NLEN) continue; turn = 0; if (last < 10 && last > 1) up = 0; len++; }
		c = keys[k][turn]; if (up && c >= 'a' && c <= 'z') c -= 32;
		s[len - 1] = c; s[len] = 0; last = k; t = now_us();
		if (k < 2) up = c == '.' || c == '!' || c == '?';
	}
}
static void notes(void) {
	static u32 sel = 0; u32 i, k; char b[18];
	for (;;) {
		screen("Notes", "Open");
		do {
			for (i = 0; i < NOTES; i++) {
				u32 c = i == sel ? ACC : BG, j; const char *s = store.note[i];
				for (j = 0; j < 17 && s[j]; j++) b[j] = s[j]; b[j] = 0;
				box(0, 21 + i * 20, W, 20, c); label(8, 24 + i * 20, 116, s[0] ? b : "Empty", i == sel ? ON : s[0] ? FG : DIM, c, 0);
			}
			k = key_wait(); if (is_back(k)) return;
			if (k == K_UP || k == 2) sel = sel ? sel - 1 : NOTES - 1; if (k == K_DOWN || k == 8) sel = (sel + 1) % NOTES;
		} while (!is_ok(k));
		edit(store.note[sel]);
	}
}

static void hand(int cx, int cy, u32 at, int from, int to, int thick, u32 c);

/* ---- to-do list ---- */
static void todo(void) {
	static u32 sel = 0; u32 i, j, k; char b[18];
	for (;;) {
		screen("To-do", "Edit"); 
		do {
			for (i = 0; i < 7; i++) {
				u32 on = i == sel, c = on ? ACC : BG, y = 20 + i * 15; const char *s = store.todo[i];
				for (j = 0; j < 15 && s[j]; j++) b[j] = s[j]; b[j] = 0;
				box(0, y, W, 15, c); round_box(7, y + 2, 12, 12, on ? ON : LINE, c);
				if (store.done[i]) cell2(9, y + 4, 8, 8, 0, 0, 8, 8, dot8, on ? ACC : tone(GRN), on ? ON : LINE);
				say(&ui, 25, y + 1, *s ? b : "-", on ? ON : store.done[i] || !*s ? DIM : FG, c);
			}
			label(0, 128, W, "* done  0 clear", DIM, BG, 1);
			k = key_wait(); if (is_back(k)) return;
			if (k == K_UP || k == 2) sel = sel ? sel - 1 : 6; if (k == K_DOWN || k == 8) sel = (sel + 1) % 7;
			if (k == K_STAR && store.todo[sel][0]) store.done[sel] = !store.done[sel];
			if (k == 0) store.todo[sel][0] = store.done[sel] = 0;
		} while (!is_ok(k));
		edit(store.todo[sel]);
	}
}

/* ---- world clock: hours from London in quarters, without summer time ---- */
static void world(void) {
	static const struct { char n[13]; signed char q; } c[] = {{"Los Angeles", -32}, {"Mexico City", -24}, {"New York", -20}, {"Sao Paulo", -12}, {"London", 0}, {"Lagos", 4}, {"Berlin", 4}, {"Cairo", 8}, {"Cape Town", 8}, {"Riyadh", 12}, {"Dubai", 16}, {"Karachi", 20}, {"Delhi", 22}, {"Dhaka", 24}, {"Jakarta", 28}, {"Singapore", 32}, {"Tokyo", 36}, {"Sydney", 40}};
	static u32 top = 0; u32 i, k, m, shown = ~0u, home_c; char b[12];
	screen("World", "I'm here"); label(0, 129, W, "No summer time", DIM, BG, 1);
	for (;;) {
		home_c = store.city;                   /* 0 = not chosen yet, else index + 1 */
		if (secs / 60 != shown) for (shown = secs / 60, i = 0; i < 6; i++) {
			u32 n_ = top + i, on = !i, bg = on ? ACC : BG, y = 21 + i * 18;
			box(0, y, W, 18, bg); say(&ui, 6, y + 3, c[n_].n, on ? ON : n_ + 1 == home_c ? ACC : FG, bg);
			m = (shown + 2880 + (home_c ? (c[n_].q - c[home_c - 1].q) * 15 : 0)) % 1440;
			if (home_c) label(78, y + 3, 46, clock_text(b, m), on ? ON : DIM, bg, 2);
		}
		k = key_pressed(); if (is_back(k)) return;
		if (is_ok(k)) { store.city = top + 1; shown = ~0u; }
		if ((k == K_DOWN || k == 8) && top < 12) { top++; shown = ~0u; } if ((k == K_UP || k == 2) && top) { top--; shown = ~0u; }
	}
}

/* ---- days until a date ---- */
static u32 day_no(u32 y, u32 m_, u32 d) { u32 n_ = d, i; for (i = 2000; i < y; i++) n_ += i & 3 ? 365 : 366; for (i = 1; i < m_; i++) n_ += month_days(y, i); return n_; }
static void days(void) {
	u32 k, v, now, to; char b[24], *e;
	for (;;) {
		screen("Days until", "Set date"); v = store.until;
		if (!v) label(0, 72, W, "Pick a date", DIM, BG, 1);
		else {
			now = day_no(year, month, day); to = day_no(v % 100 + 2000, v / 100 % 100, v / 10000);
			b[11] = 0; line(&big, 0, 44, W, num(b + 11, to > now ? to - now : now - to, 1), ACC, BG, 1);
			label(0, 82, W, to == now ? "It is today!" : to > now ? "days to go" : "days ago", FG, BG, 1);
			e = putn(b, v / 10000, 1); *e++ = ' '; e = put(put(e, mon[v / 100 % 100 - 1]), " "); putn(e, 2000 + v % 100, 4); label(0, 104, W, b, DIM, BG, 1);
		}
		do { k = key_wait(); if (is_back(k)) return; } while (!is_ok(k));
		v = enter("Days until", "Day month year: 311227", 6);
		if (v != ~0u && v / 100 % 100 - 1 < 12 && v / 10000 - 1 < month_days(2000 + v % 100, v / 100 % 100)) store.until = v;
	}
}

/* ---- SOS with the torch ---- */
static void sos(void) {
	static const u8 on[] = {1, 1, 1, 3, 3, 3, 1, 1, 1}; u32 i, k, t; char b[2] = {0, 0};
	screen("SOS light", ""); label(0, 112, W, "Flashes S O S", DIM, BG, 1);
	for (;;) for (i = 0; i < 9; i++) {
		for (k = 0; k < 3; k++) { b[0] = "SOS"[k]; line(&ui, 34 + k * 20, 90, 20, b, i / 3 == k ? ACC : DIM, BG, 1); }
		round_box(38, 32, 52, 52, YEL, BG); torch(1);
		for (t = now_us(); now_us() - t < on[i] * 200000;) if (is_back(key_pressed())) goto out;
		round_box(38, 32, 52, 52, SURF, BG); torch(0);
		for (t = now_us(); now_us() - t < (i == 8 ? 1400000 : i % 3 == 2 ? 600000 : 200000);) if (is_back(key_pressed())) goto out;
	}
out: torch(torch_on);
}

/* ---- bird: press to flap through the gaps ---- */
static void bird(void) {
	static u16 best;
	do {
		u32 score = 0, k, t = now_us(), wait = 1; int y = 70 << 4, v = 0, px_ = W, gap = 60, oy;
		game_bar("Bird", 0); box(0, 24, W, 136, BG); label(0, 120, W, "OK = flap", DIM, BG, 1);
		for (;;) {
			while (now_us() - t < 26000) ;
			t = now_us(); k = key_pressed(); if (is_back(k)) return;
			oy = y >> 4;
			if (k != NONE) { if (wait) { wait = 0; box(0, 118, W, 18, BG); } v = -44; }
			if (!wait) {
				v += 5; y += v; if (y < 24 << 4) { y = 24 << 4; v = 0; }
				px_ -= 2;                          /* one pipe at a time, 18 wide with a 46 gap */
				if (px_ < -18) { px_ = W - 2; gap = 32 + rnd() % 74; game_bar("Bird", ++score); }
				if (px_ >= 0) { box(px_, 24, 2, gap - 24, GRN); box(px_, gap + 46, 2, 114 - gap, GRN); }
				if (px_ + 18 >= 0 && px_ + 18 <= W - 2) box(px_ + 18, 24, 2, 136, BG);
				flush();
				if (y >> 4 > 151 || (px_ < 32 && px_ + 18 > 24 && (y >> 4 < gap || (y >> 4) + 8 > gap + 46))) break;
			}
			if (oy != y >> 4) box(24, oy, 8, 8, BG);
			cell2(24, y >> 4, 8, 8, 0, 0, 8, 8, dot8, YEL, BG);
			flush();
		}
		wait_ms(500); if (!game_over(score, &best)) return;
	} while (1);
}

/* ---- pong: first to 5 ---- */
static void pong(void) {
	static u16 best;
	do {
		u32 k, t = now_us(), me = 0, it = 0, hold = 30; int a = 80, c = 80, x = 61 << 4, y = 90 << 4, dx = -20, dy = 9, ox, oy, aim; char b[4] = "0:0";
		game_bar("Pong", 0); box(0, 24, W, 136, BG);
		while (me < 5 && it < 5) {
			if (hold == 30) { b[0] = '0' + me; b[2] = '0' + it; line(&mid, 60, 2, 62, b, FG, SURF, 2); }
			while (now_us() - t < 20000) ;
			t = now_us(); k = key_pressed(); if (is_back(k)) return; k = key_down();
			if ((k == K_UP || k == 2) && a > 26) a -= 3; if ((k == K_DOWN || k == 8) && a < 132) a += 3;
			aim = (y >> 4) - 10; if (dx > 0 && x > 40 << 4) { if (c < aim && c < 132) c += 2; if (c > aim && c > 26) c -= 2; }
			box(2, a - 3 < 24 ? 24 : a - 3, 4, 3, BG); box(2, a, 4, 26, ACC); box(2, a + 26, 4, a + 29 > 160 ? 160 - a - 26 : 3, BG); flush();
			box(122, c - 3 < 24 ? 24 : c - 3, 4, 3, BG); box(122, c, 4, 26, RED); box(122, c + 26, 4, c + 29 > 160 ? 160 - c - 26 : 3, BG); flush();
			ox = x >> 4; oy = y >> 4;
			if (hold) hold--;
			else {
				x += dx; y += dy;
				if (y < 24 << 4) { y = 24 << 4; dy = -dy; } if (y > 154 << 4) { y = 154 << 4; dy = -dy; }
				if (x < 6 << 4 && dx < 0) { if ((y >> 4) + 6 > a && y >> 4 < a + 26) { dx = -dx + 1; dy = ((y >> 4) + 3 - a - 13) * 2; x = 6 << 4; } else it++; }
				if (x > 116 << 4 && dx > 0) { if ((y >> 4) + 6 > c && y >> 4 < c + 26) { dx = -dx - 1; dy += (int)(rnd() % 9) - 4; x = 116 << 4; } else me++; }
				if (x < 6 << 4 || x > 116 << 4) { x = 61 << 4; y = 90 << 4; dx = dx < 0 ? 20 : -20; dy = (int)(rnd() % 21) - 10; hold = 30; }
			}
			box(ox, oy, 6, 6, BG); cell2(x >> 4, y >> 4, 6, 6, 0, 0, 6, 6, dot6, FG, BG); flush();
		}
		b[0] = '0' + me; b[2] = '0' + it; line(&mid, 60, 2, 62, b, FG, SURF, 2);
		wait_ms(400); if (!game_over(me, &best)) return;
	} while (1);
}

/* ---- noughts and crosses against the phone ---- */
static u32 won(const u8 *s, u32 p) {
	static const u16 w[] = {7, 56, 448, 73, 146, 292, 273, 84}; u32 i, m_ = 0;
	for (i = 0; i < 9; i++) if (s[i] == p) m_ |= 1 << i;
	for (i = 0; i < 8; i++) if ((m_ & w[i]) == w[i]) return 1; return 0;
}
static u32 reply_move(u8 *s) {
	static const u8 order[] = {4, 0, 2, 6, 8, 1, 3, 5, 7}; u32 p, i, r_;
	for (p = 2; p; p--) for (i = 0; i < 9; i++) if (!s[i]) { s[i] = p; r_ = won(s, p); s[i] = 0; if (r_) return i; }   /* win, else block */
	if (rnd() & 1) for (i = 0; i < 9; i++) { p = rnd() % 9; if (!s[p]) return p; }                                    /* sometimes careless */
	for (i = 0; !s[order[i]] ? 0 : 1; i++) ;
	return order[i];
}
static void noughts(void) {
	u32 i, k, at, left; u8 s[9];
	do {
		for (i = 0; i < 9; i++) s[i] = 0; at = 4; left = 9; screen("Noughts", "Play");
		for (;;) {
			for (i = 0; i < 9; i++) {
				u32 x = 13 + i % 3 * 35, y = 22 + i / 3 * 35, bg = i == at ? LINE : SURF;
				round_box(x, y, 33, 33, bg, BG);
				if (s[i] == 1) { hand(x + 16, y + 16, 7, -150, 150, 28, ACC); hand(x + 16, y + 16, 23, -150, 150, 28, ACC); }
				if (s[i] == 2) { round_box(x + 7, y + 7, 19, 19, RED, bg); round_box(x + 11, y + 11, 11, 11, bg, RED); }
			}
			if (won(s, 1) || won(s, 2) || !left) break;
			k = key_wait(); if (is_back(k)) return;
			if (k == K_LEFT) at = at % 3 ? at - 1 : at + 2; if (k == K_RIGHT) at = at % 3 < 2 ? at + 1 : at - 2;
			if (k == K_UP) at = (at + 6) % 9; if (k == K_DOWN) at = (at + 3) % 9; if (k - 1 < 9) at = k - 1;
			if ((is_ok(k) || k - 1 < 9) && !s[at]) { s[at] = 1; left--; if (left && !won(s, 1)) { s[reply_move(s)] = 2; left--; } }
		}
		label(0, 128, W, won(s, 1) ? "You win!" : won(s, 2) ? "Phone wins" : "A draw", won(s, 1) ? tone(GRN) : FG, BG, 1); soft("Again", "Back");
		do { k = key_wait(); if (is_back(k)) return; } while (!is_ok(k) && k != 5);
	} while (1);
}

/* ---- pairs: find the matching icons ---- */
static void p_card(u32 i, u32 pic, u32 up, u32 on) {
	u32 x = 5 + (i & 3) * 30, y = 25 + (i >> 2) * 30, c = up ? CREAM : SURF;
	round_box(x, y, 28, 28, on ? ACC : c, BG); if (on) round_box(x + 2, y + 2, 24, 24, c, ACC);
	if (up) cell2(x + 4, y + 4, 20, 20, 0, 0, 20, 20, icons[pic], INK, c);
}
static void pairs(void) {
	static const u8 pic[] = {0, 1, 6, 8, 11, 7, 5, 16}; static u16 best; u32 i, j, k, at, was, one, left, turns; u8 c[16], up[16];
	do {
		for (i = 0; i < 16; i++) { c[i] = pic[i >> 1]; up[i] = 0; }
		for (i = 15; i; i--) { j = rnd() % (i + 1); k = c[i]; c[i] = c[j]; c[j] = k; }
		at = turns = 0; left = 8; one = 16; game_bar("Pairs", 0); box(0, 24, W, 136, BG);
		for (i = 0; i < 16; i++) p_card(i, 0, 0, i == at);
		while (left) {
			k = key_wait(); if (is_back(k)) return; was = at;
			if (k == K_LEFT || k == 4) at = (at & 12) | ((at + 3) & 3); if (k == K_RIGHT || k == 6) at = (at & 12) | ((at + 1) & 3);
			if (k == K_UP || k == 2) at = (at + 12) & 15; if (k == K_DOWN || k == 8) at = (at + 4) & 15;
			if ((is_ok(k) || k == 5) && !up[at]) {
				up[at] = 1; p_card(at, c[at], 1, 1);
				if (one > 15) one = at;
				else {
					game_bar("Pairs", ++turns); flush();
					if (c[one] == c[at]) left--; else { wait_ms(900); up[one] = up[at] = 0; p_card(one, 0, 0, 0); }
					one = 16;
				}
			}
			p_card(was, c[was], up[was], 0); p_card(at, c[at], up[at], 1);
		}
		wait_ms(500); if (!best || turns < best) best = turns;
		round_box(10, 60, 108, 44, CREAM, KEEP); { char b[20]; putn(put(b, "Done in "), turns, 1); label(16, 67, 96, b, INK, CREAM, 1); putn(put(b, "Best "), best, 1); label(16, 84, 96, b, RGB(90, 94, 110), CREAM, 1); }
		soft("Again", "Back"); do { k = key_wait(); if (is_back(k)) return; } while (!is_ok(k) && k != 5);
	} while (1);
}

/* ---- reflex ---- */
static void reflex(void) {
	static u32 best = 0; u32 t, k, ms; char b[20];
	screen("Reflex", "Start"); label(0, 60, W, "Press a key when", FG, BG, 1); label(0, 76, W, "the box turns green", FG, BG, 1);
	do {
		do { k = key_wait(); if (is_back(k)) return; } while (!is_ok(k) && k != 5);
		screen("Reflex", "Start"); round_box(24, 26, 80, 60, RED, BG); label(0, 96, W, "Wait...", DIM, BG, 1); flush();
		ms = 1200 + rnd() % 2600;
		for (t = now_us(), k = NONE; now_us() - t < ms * 1000 && k == NONE;) k = key_pressed();
		if (is_back(k)) return;
		if (k != NONE) { label(0, 96, W, "Too early!", RED, BG, 1); continue; }
		round_box(24, 26, 80, 60, GRN, BG); flush();
		for (t = now_us(); (k = key_down()) == NONE && now_us() - t < 5000000;) ;
		ms = (now_us() - t) / 1000; if (!best || ms < best) best = ms;
		put(putn(b, ms, 1), " ms"); label(0, 96, W, b, FG, BG, 1); put(putn(put(b, "Best "), best, 1), " ms"); label(0, 114, W, b, DIM, BG, 1);
		while (key_down() != NONE) key_pressed(); key_pressed();
	} while (1);
}

/* ---- menu and home ---- */
#define APPS 27                             /* three pages of 3 x 3, in the order of icons[] */
static const struct { const char *name; void (*run)(void); u16 c; } apps[APPS] = {
	{"Phone", phone_app, GRN}, {"Snake", snake, TEA}, {"Blocks", blocks, PUR}, {"2048", g2048, ORG}, {"Bricks", bricks, RED}, {"Mines", mines, BLU},
	{"Dice", dice, PNK}, {"Paint", paint, YEL}, {"Torch", torch_app, GOLD}, {"Stopwatch", stopwatch, TEA}, {"Timer", timer, ORG}, {"Alarm", alarm, RED},
	{"Calculator", calculator, BLU}, {"Convert", convert, GRN}, {"Calendar", calendar, PNK}, {"Notes", notes, YEL}, {"Settings", settings, RGB(146, 152, 172)}, {"About", about, PUR},
	{"To-do", todo, GRN}, {"World", world, BLU}, {"Days until", days, RED}, {"SOS light", sos, ORG}, {"Bird", bird, YEL}, {"Pong", pong, TEA}, {"Noughts", noughts, PNK}, {"Pairs", pairs, PUR}, {"Reflex", reflex, GOLD}};
static void app_tile(u32 i, u32 on) {
	u32 x = 5 + i % 3 * 41, y = 19 + i % 9 / 3 * 41, c = on ? apps[i].c : SURF;
	round_box(x, y, 36, 36, c, BG); cell2(x + 8, y + 8, 20, 20, 0, 0, 20, 20, icons[i], on ? INK : tone(apps[i].c), c);
}
static void menu(void) {
	static u32 sel = 0; u32 i, k, old, page; char b[12];
	for (;;) {
		page = sel / 9; set_theme(); box(0, 0, W, H, BG); say(&ui, 6, 2, clock_text(b, secs / 60), DIM, BG); battery(4, DIM, BG);
		for (i = 0; i < 3; i++) cell2(64 + i * 9, 5, 6, 6, 0, 0, 6, 6, dot6, i == page ? ACC : LINE, BG);
		for (i = page * 9; i < page * 9 + 9; i++) app_tile(i, i == sel);
		for (k = NONE; sel / 9 == page;) {
			box(0, 144, W, 16, SURF); label(0, 145, W, apps[sel].name, FG, SURF, 1);
			old = sel; k = key_wait();
			if (is_back(k)) return;
			if (k == K_STAR && pc) { leave = 1; return; }     /* shortcut: PC link */
			if (k == K_LEFT) sel = sel ? sel - 1 : APPS - 1; if (k == K_RIGHT) sel = sel == APPS - 1 ? 0 : sel + 1;
			if (k == K_UP) sel = (sel + APPS - 3) % APPS; if (k == K_DOWN) sel = (sel + 3) % APPS;
			if (k == K_HASH) sel = (page + 1) * 9 % APPS;       /* next page */
			if (k - 1 < 9) sel = page * 9 + k - 1;    /* 1-9 open an app on this page directly */
			if (sel != old && sel / 9 == page) { app_tile(old, 0); app_tile(sel, 1); }
			if (is_ok(k) || k - 1 < 9) break;
		}
		if (sel / 9 != page) continue;
		apps[sel].run();
		if (leave) return;
	}
}

/* ---- home screen ---- */
static void hand(int cx, int cy, u32 at, int from, int to, int thick, u32 c) {   /* a smooth line from the centre; lengths in 1/16 dot, at = 0..59 */
	int s = sine[at % 60], o = -sine[(at + 15) % 60], x, y, r = (to >> 4) + 2, x0 = cx - r, y0 = cy - r, a, l, d;
	for (y = 0; y <= 2 * r; y++) for (x = 0; x <= 2 * r; x++) {
		int dx = (x - r) * 16, dy = (y - r) * 16;
		l = (dx * s + dy * o) >> 8; d = (dx * o - dy * s) >> 8; if (d < 0) d = -d;
		if (l < from) d += from - l; if (l > to) d += l - to;
		a = thick - d + 8; if (a <= 0) continue; if (a > 16) a = 16;
		window(x0 + x, y0 + y, 1, 1); px(mix(fb[(y0 + y) * W + x0 + x], c, a, 16));
	}
}
static void shortcut(void) { if (keep->key == 8) torch(torch_on = !torch_on); else apps[keep->key].run(); }
static void home_draw(void) {
	static const char wd[7][4] = {"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"}; static const u8 tops[] = {24, 44, 82};
	u32 m = secs / 60 % 60, h24 = secs / 3600, h = keep->h12 ? (h24 + 11) % 12 + 1 : h24, y = tops[keep->place], i, c = keep->ink == 1 ? accents[0][keep->accent] : keep->ink == 2 ? INK : 0xFFFF;
	char b[20], *e; const font_t *f = keep->clock ? &thin : &big;
	set_theme();
	scene = keep->wall ? keep->wall + 2 : h24 >= 20 || h24 < 6 ? 2 : h24 >= 17 || h24 < 8 ? 1 : 0;
	wall_box(0, 0, W, H);
	if (keep->clock < 2) {
		e = putn(b, h, keep->h12 ? 1 : 2); *e++ = ':'; putn(e, m, 2); say(f, (W - width(f, b)) / 2, y, b, c, WALL); y += 35;
	} else if (keep->clock == 2) {
		putn(b, h, keep->h12 ? 1 : 2); say(&huge, 64 - width(&huge, b) / 2, 18, b, c, WALL); putn(b, m, 2); say(&huge, 64 - width(&huge, b) / 2, 62, b, keep->ink == 1 ? 0xFFFF : accents[0][keep->accent], WALL); y = 109;
	} else {
		for (i = 0; i < 60; i += 5) hand(64, 58, i, i % 15 ? 560 : 520, 600, i % 15 ? 6 : 14, c);
		hand(64, 58, (h24 % 12 * 5 + m / 12) % 60, 0, 320, 24, c); hand(64, 58, m, 0, 480, 17, c); hand(64, 58, 0, 0, 1, 40, accents[0][keep->accent]); y = 103;
	}
	*b = 0;
	if (keep->date_on) { e = put(put(b, wd[weekday(year, month, day)]), " "); e = putn(e, day, 1); *e++ = ' '; e = put(e, mon[month - 1]); } else e = b;
	if (keep->h12) e = put(e, e == b ? "" : "  "), e = put(e, h24 > 11 ? "PM" : "AM");
	if (e != b) say(&ui, (W - width(&ui, b)) / 2, y, b, c, WALL);
	if (alarm_on) cell2(4, 2, 20, 20, 0, 0, 20, 20, icons[11], c, WALL);
	if (keep->bat < 2) battery(5, 0xFFFF, WALL);
	if (keep->bat == 1) { put(putn(b, battery_percent(), 1), "%"); say(&ui, 102 - width(&ui, b), 3, b, 0xFFFF, WALL); }
	say(&ui, 6, 145, "Menu", 0xFFFF, WALL); e = (char *)apps[keep->key].name; say(&ui, W - 6 - width(&ui, e), 145, e, 0xFFFF, WALL);
}
static void customise(void) {              /* the real home screen, with one option at a time below it */
	static const char *const what[] = {"Wallpaper", "Clock", "Clock place", "Clock colour", "Date", "Hours", "Battery", "Right key"},
		*const wall_n[] = {"Hills, by time", "Aurora", "Ocean", "Forest", "City", "Desert", "Space", "Waves", "Plain"}, *const clock_n[] = {"Bold", "Light", "Tall", "Hands"},
		*const place_n[] = {"Top", "Middle", "Low"}, *const ink_n[] = {"White", "Accent", "Dark"}, *const on_n[] = {"Hidden", "Shown"}, *const h_n[] = {"24 hours", "12 hours"}, *const bat_n[] = {"Icon", "Icon and %", "Hidden"};
	static const struct { const char *const *n; u8 count; } opt[] = {{wall_n, 9}, {clock_n, 4}, {place_n, 3}, {ink_n, 3}, {on_n, 2}, {h_n, 2}, {bat_n, 3}, {0, APPS}};
	u8 *val[] = {&keep->wall, &keep->clock, &keep->place, &keep->ink, &keep->date_on, &keep->h12, &keep->bat, &keep->key}; u32 sel = 0, k, i, n;
	for (;;) {
		home_draw(); n = opt[sel].count;
		round_box(4, 118, 120, 38, SURF, KEEP); label(10, 121, 80, what[sel], DIM, SURF, 0);
		for (i = 0; i < 8; i++) box(90 + i * 4, 127, 3, 2, i == sel ? ACC : LINE);
		label(22, 138, 84, sel == 7 ? apps[*val[7]].name : opt[sel].n[*val[sel]], FG, SURF, 1); say(&ui, 10, 138, "<", ACC, SURF); say(&ui, 111, 138, ">", ACC, SURF);
		k = key_wait();
		if (is_back(k) || is_ok(k)) return;
		if (k == K_UP || k == 2) sel = (sel + 7) & 7; if (k == K_DOWN || k == 8) sel = (sel + 1) & 7;
		if (k == K_LEFT || k == 4) *val[sel] = (*val[sel] + n - 1) % n; if (k == K_RIGHT || k == 6) *val[sel] = (*val[sel] + 1) % n;
	}
}
static void home(void) {
	u32 k, shown;
	for (leave = 0; !leave;) {
		for (shown = ~0u, k = NONE; k == NONE;) {
			if (secs / 60 != shown) { shown = secs / 60; home_draw(); }
			k = key_pressed();
			if (k == K_RSK) { shortcut(); if (keep->key == 8) k = NONE; }
			if (k == K_STAR && pc) leave = 1;
			if (k == K_HASH) { backlight(0); panel_start((panel + 1) % PANELS); panel_colours(keep->colours); window(0, 0, W, H); backlight(keep->bright); break; }   /* next screen type */
		}
		if (is_ok(k) || (k >= K_UP && k <= K_RIGHT)) menu();
	}
	torch(torch_on = 0);
}

static void ui_init(void) {
	u32 i; u8 *s = (u8 *)&store;
	if (store.magic != 0x45544F4E) { for (i = 0; i < sizeof store; i++) s[i] = 0; store.magic = 0x45544F4E; }   /* "NOTE" */
	if (store.magic2 != 0x4F444F54) { for (s = (u8 *)&store.magic2; s < (u8 *)(&store + 1); s++) *s = 0; store.magic2 = 0x4F444F54; }   /* "TODO" */
	if (keep->magic == 0x454D4954) { year = keep->date >> 16; month = keep->date >> 8 & 255; day = keep->date & 255; secs = keep->secs; keep->magic = 0; }   /* "TIME" */
	if (keep->kmagic == 0x3345454B) { keep->kmagic = 0x3445454B; keep->colours = keep->h12 = 1; }   /* settings from the version before */
	if (keep->kmagic != 0x3445454B) {      /* "KEE4" */
		for (s = &keep->bright; s < (u8 *)(keep + 1); s++) *s = 0;
		keep->kmagic = 0x3445454B; keep->bright = 5; keep->text = 1; keep->date_on = 1; keep->key = 8;
		keep->colours = keep->h12 = 1;
	}
	set_theme();
	awake_us = now_us(); torch(0);
}
