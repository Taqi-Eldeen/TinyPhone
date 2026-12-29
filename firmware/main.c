/* TinyPhone: a small firmware for the MT6260 "C105M" Nokia clone. Runs from internal RAM only. */
#include <stdint.h>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32;
#define R16(a) (*(volatile u16 *)(a))
#define R32(a) (*(volatile u32 *)(a))
#include "art.h"
#include "panels.h"

/* ---- PC link: functions inside the boot ROM, see mediatek_flash/payload/entry.c ---- */
typedef struct { void *x[9]; int (*send32)(u32, int); } usbio_t;
static usbio_t *pc;

/* ---- time ---- */
static u32 now_us(void) { return R32(0xA0180088); }
static void wait_us(u32 us) { u32 t = now_us(); while (now_us() - t < us); }
static void wait_ms(u32 ms) { while (ms--) wait_us(1000); }

/* pause so each message leaves before the next step can break USB */
static void report(u32 v) { if (pc) { pc->send32(v, 1); wait_ms(20); } }

/* ---- chip set-up: same registers and values as the stock firmware ---- */
static void pins_init(void) {
	static const u16 dir[] = {0xF807, 0xF0BF, 0x6DFF, 0xD600, 0x1FF}, out[] = {6, 0x80, 0x4560, 0, 0};
	static const u16 pull[] = {0x7F8, 0xF40, 0x9200, 0x9FF, 0}, psel[] = {0x7F8, 0xF40, 0x1000, 0, 0};
	static const u16 pupd[] = {0x2C00, 0xFF94, 0x3FF}, res[] = {0xD3C0, 0x2B, 0x3F0, 0, 0x40, 0};
	static const u32 mode[] = {0x11111111, 0x11111111, 0x11330100, 0x11111111, 0x12221111,
		0x11100102, 0x11111111, 0x11311111, 0x11111111, 1};
	u32 i, g = 0xA0020000;
	for (i = 0; i < 5; i++) {
		R16(g + 0x300 + i * 16) = out[i]; R16(g + 0x200 + i * 16) = 0; R16(g + i * 16) = dir[i];
		R16(g + 0x100 + i * 16) = pull[i]; R16(g + 0x500 + i * 16) = psel[i];
	}
	for (i = 0; i < 3; i++) R16(g + 0xA00 + i * 16) = pupd[i];
	for (i = 0; i < 6; i++) R16(g + 0xB00 + i * 16) = res[i];
	for (i = 0; i < 10; i++) R32(g + 0xC00 + i * 16) = mode[i];
}

/* ---- screen: 128x160, serial ---- */
#define LCD 0xA0450000
#define W 128
#define H 160
#define RGB(r, g, b) ((r) >> 3 << 11 | (g) >> 2 << 5 | (b) >> 3)
static u16 panel_id;

static void lcd_gap(void) { R32(LCD + 0x28) &= ~7; R32(LCD + 0x28); }
static void lcd_pace(void) { volatile u32 n = 20; while (--n); }     /* same delay loop as stock */
static void lcd_cmd(u32 v) { lcd_gap(); R16(LCD + 0xF80) = v; lcd_pace(); }
static void lcd_dat(u32 v) { lcd_gap(); R16(LCD + 0xF90) = v; lcd_pace(); }

/* pin 36 = bank 2 (16 pins per bank), bit 4 */
static void lcd_reset(void) {              /* both reset lines, with stock's timing */
	R16(LCD + 0x10) = 1; wait_ms(120);
	R16(LCD + 0x10) = 0; wait_ms(300);
	R16(LCD + 0x10) = 1; wait_ms(300);
	R32(0xA0020C40) &= ~0xF0000;
	R16(0xA0020024) = 1 << 4;
	R16(0xA0020324) = 1 << 4; wait_ms(10);
	R16(0xA0020328) = 1 << 4; wait_ms(10);
	R16(0xA0020324) = 1 << 4; wait_ms(120);
}

static u32 lcd_read(u32 cmd) {             /* returns the first three bytes */
	u32 i, v = 0;
	R32(LCD + 0x28) &= ~(1 << 24); R32(LCD + 0x2C) &= ~1;
	lcd_cmd(cmd);
	R32(LCD + 0x28) = (R32(LCD + 0x28) & ~7) | 1;
	(void)R16(LCD + 0xF90); lcd_pace();     /* 9 dummy bits, then plain bytes */
	lcd_gap();
	for (i = 0; i < 3; i++) { v = v << 8 | (R16(LCD + 0xF90) & 0xFF); lcd_pace(); }
	R32(LCD + 0x2C) |= 1; R32(LCD + 0x28) |= 1 << 24;
	return v;
}

#define PANELS (sizeof(panels) / sizeof(*panels))
static u32 panel, tab_inv, tab_dir;
static void panel_start(u32 i) {
	const u8 *p = panels[i].init; u32 n;
	panel = i; panel_id = panels[i].id; tab_inv = tab_dir = 0;
	lcd_reset();
	while ((n = *p++) != 0xFF) {
		if (n == 0x80) { wait_ms(*p++); continue; }
		if (*p == 0x21) tab_inv = 1;
		if (*p == 0x36) tab_dir = p[1];
		lcd_cmd(*p++);
		while (n--) lcd_dat(*p++);
	}
}
/* bit 0: opposite of the table's colour inversion, bit 1: red and blue swapped */
static void panel_colours(u32 fix) {
	lcd_cmd((tab_inv ^ fix) & 1 ? 0x21 : 0x20); lcd_cmd(0x36); lcd_dat(tab_dir ^ (fix & 2) << 2);
}

/* The boot ROM leaves the main PLL off and the screen block freezes the chip without it.
   Same steps as stock, minus the dividers (0xA0010104, 0xA0010108): writing those froze the phone over USB. */
static void lcd_clock(void) {
	R16(0xA0170048) = 0; R16(0xA017004C) = 0; R16(0xA0170700) = 0; wait_us(20);
	R16(0xA0170640) = 1; R16(0xA0170100) |= 1; wait_us(200);
}

static void lcd_init(void) {
	u32 i, id;
	lcd_clock(); report(4);
	R16(0xA0010320) = 0x81; wait_us(100);
	R32(LCD + 0x80) = 0; R16(LCD + 0x10) = 0;
	R32(LCD + 0x28) = (R32(LCD + 0x28) & ~0x1F) | 0x01000008;
	R32(LCD + 0x1C) = (R32(LCD + 0x1C) & ~0xFFFFFF) | 0x22AA44;
	R32(0xA001011C) = (R32(0xA001011C) & ~0x180) | 0x80;   /* clock choice 1: stock's 0 froze this phone */
	R32(0xA0020C50) = (R32(0xA0020C50) & ~0xF000) | 0x1000;   /* pin 43 to the screen, as stock does here */
	R16(LCD + 0x10) = 1; wait_ms(50);
	lcd_reset();
	id = lcd_read(0x04); report(id); report(lcd_read(0xD3)); report(lcd_read(0xDA));
	for (i = 0; i < PANELS; i++)
		if ((u16)(id >> 8) == panels[i].id || id >> 16 == panels[i].id || (u16)id == panels[i].id) break;
	panel_start(id && i < PANELS ? i : 1);                   /* unknown: GC9106 is the most common */
}

/* Everything is drawn into fb; flush() sends the changed part of each row to the screen. */
#define FAR __attribute__((section(".far")))       /* big memory, not cleared at start */
static FAR u16 fb[W * H];
static u8 row_lo[H], row_hi[H];            /* changed columns of each row: lo <= x < hi */
static u16 *fb_at; static u32 fb_x, fb_w; static volatile u32 off_screen;   /* off_screen is watched by emu.py */
static void window(u32 x, u32 y, u32 w, u32 h) {
	u32 i;
	if (x + w > W || y + h > H) { off_screen = 1; x = y = 0; }
	fb_at = fb + y * W + x; fb_x = 0; fb_w = w;
	for (i = y; i < y + h; i++) {
		if (!row_hi[i] || row_lo[i] > x) row_lo[i] = x;
		if (row_hi[i] < x + w) row_hi[i] = x + w;
	}
}
static void px(u32 c) { *fb_at++ = c; if (++fb_x == fb_w) { fb_x = 0; fb_at += W - fb_w; } }
static void box(u32 x, u32 y, u32 w, u32 h, u32 c) { window(x, y, w, h); for (w *= h; w--;) px(c); }
static void flush(void) {
	u32 y, e, lo, hi, l, h, x, c;
	for (y = 0; y < H; y = e) {
		e = y + 1; if (!row_hi[y]) continue;
		lo = row_lo[y]; hi = row_hi[y];
		for (; e < H && row_hi[e]; e++) {  /* take more rows while that wastes few pixels */
			l = lo < row_lo[e] ? lo : row_lo[e]; h = hi > row_hi[e] ? hi : row_hi[e];
			if ((h - l) * (e - y + 1) > (hi - lo) * (e - y) + row_hi[e] - row_lo[e] + 40) break;
			lo = l; hi = h;
		}
		lcd_cmd(0x2A); lcd_dat(0); lcd_dat(lo); lcd_dat(0); lcd_dat(hi - 1);
		lcd_cmd(0x2B); lcd_dat(0); lcd_dat(y); lcd_dat(0); lcd_dat(e - 1);
		lcd_cmd(0x2C);
		for (l = y; l < e; l++) { for (x = lo; x < hi; x++) { c = fb[l * W + x]; lcd_dat(c >> 8); lcd_dat(c & 0xFF); } row_hi[l] = 0; }
	}
}

/* ---- keys ---- */
enum { K_STAR = 10, K_HASH, K_UP = 14, K_DOWN, K_LEFT, K_RIGHT, K_OK, K_LSK = 20, K_RSK, K_CALL, K_END, NONE = 0xFE };
static const u8 keymap[72] = {   /* stock table (flash 0xC0518), with OK and left menu swapped: checked on the phone */
	21, 5, 4, 6, NONE, NONE, NONE, NONE, 23, 17, 8, 7, 9, NONE, NONE, NONE, NONE, 23,
	14, 16, 20, 22, NONE, NONE, NONE, NONE, 23, 18, 2, 1, 3, NONE, NONE, NONE, NONE, 23,
	15, 0, 10, 11, NONE, NONE, NONE, NONE, 23, NONE, NONE, NONE, NONE, NONE, NONE, NONE, NONE, 23,
	NONE, NONE, NONE, NONE, NONE, NONE, NONE, NONE, 23, NONE, NONE, NONE, NONE, NONE, NONE, NONE, NONE, 23 };
static u32 key_down(void) {
	static u8 seen_up; u32 i;
	for (i = 0; i < 72; i++)
		if (!(R16(0xA00D0004 + (i >> 4) * 4) >> (i & 15) & 1)) return keymap[i];
	/* End is the power key, bit 15 low = pressed; ignored until it has been seen released */
	if (R16(0xA0700A80) >> 15) seen_up = 1; else if (seen_up) return K_END;
	return NONE;
}

/* ---- lights ---- */
static void backlight(u32 level) {         /* 0..7; channels 0-2 = screen, 3 = torch */
	u32 a;
	for (a = 0xA0700C10; a <= 0xA0700C30; a += 16) {   /* bit 0 = on, bit 1 = steady (dark without it), 6:4 = current */
		R16(a + 4) |= 1;
		R16(a) = 0x2000 | (level ? level << 4 | 3 : 0);
	}
	R16(0xA0700C80) = level ? 3 : 0;       /* keypad light */
}

static void torch(u32 on) { R16(0xA0700C44) |= 1; R16(0xA0700C40) = on ? 0x2073 : 0x2000; }

/* ---- battery: voltage through the chip's own meter ---- */
static u32 battery_mv(void) {
	u32 i, n, sum = 0;
	R16(0xA0730010) = 4;                   /* meter clock on */
	R16(0xA0700A28) |= 0x70;               /* connect the battery to it, as stock does */
	R16(0xA0790000) = 0; R16(0xA0790008) = 0;
	for (i = 0; i < 8; i++) {
		R16(0xA0790004) = 0; R16(0xA0790004) = 1;
		wait_us(30);
		for (n = 0; n < 1000 && R16(0xA079000C) & 1; n++);
		sum += R16(0xA0790010) & 0x3FF;
	}
	return sum * 700 / 1023;               /* 5.6 V full scale / 8 samples */
}

#include "ui.c"
#include "apps.c"
#pragma clang section text="" rodata=""

int fw_main(usbio_t *io, u32 sp) {
	pc = io;
	/* watchdog: if set-up freezes, the chip resets after about 10 s */
	R16(0xA0030004) = 640 << 5 | 8; R16(0xA0030008) = 0x1971; R16(0xA0030000) = 0x2201;
	R32(0xA0180080) = 0x11530001;                /* 1 MHz timer on */
	last_tick = now_us();                        /* the PC's time was set just before this */
	report(0x544E5950); report(sp);              /* "TNYP" */
	pins_init(); R16(0xA00D0018) = 0x400; R16(0xA00D0024) = 1; report(2);
	lcd_init(); report(3);
	ui_init(); panel_colours(keep->colours); box(0, 0, W, H, BG); flush(); backlight(keep->bright);
	report(battery_mv());
	R16(0xA0030000) = 0x2200;                    /* set-up done, watchdog off */
	report(panel_id); report(0xE0D);
	home();
	screen("PC link", 0); label(0, 74, W, "Waiting for the PC", FG, BG, 1); flush();
	return 0;
}
