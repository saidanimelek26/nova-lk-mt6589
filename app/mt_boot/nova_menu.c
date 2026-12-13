/*
 * NovaLK boot menu for the MT6589 / Supra M845G tablet.
 *
 * Three entries:
 *
 *   1. Reboot to Fastboot
 *   2. Boot to System      (default)
 *   3. Reboot to Recovery
 *
 * Draws through the MT6589 video backend in dev/video/mtk_cfb.c.
 * VOL_UP/VOL_DOWN move the selection, POWER confirms, and taps on the
 * Goodix GT911 are handled by nova_touch.c.
 *
 * The menu only sets g_boot_mode and returns; the MTK loader then takes
 * the normal, recovery or fastboot path.
 */

#include <stdio.h>
#include <string.h>
#include <sys/types.h>

#include <platform/mt_typedefs.h>
#include <platform/boot_mode.h>
#include <platform/mt_gpt.h>
#include <platform/mt_pmic.h>
#include <platform/mt_leds.h>
#include <target/cust_key.h>
#include <video.h>

extern BOOTMODE g_boot_mode;
extern bool g_boot_menu;
extern BOOL mtk_detect_key(unsigned short key);
extern void nova_charger_init(void) __attribute__((weak));
extern void nova_charger_poll(void) __attribute__((weak));
extern int nova_charger_online(void) __attribute__((weak));
extern int nova_battery_percent(void) __attribute__((weak));
extern int nova_battery_mv(void) __attribute__((weak));
extern int nova_charging_current(void) __attribute__((weak));
extern int nova_charger_full(void) __attribute__((weak));
extern int nova_touch_init(void);
extern int nova_touch_poll(int *x, int *y, int *pressed);

#ifndef NOVA_MENU_TIMEOUT_MS
#define NOVA_MENU_TIMEOUT_MS 0
#endif

#ifndef NOVA_TOUCH_ENABLE
#define NOVA_TOUCH_ENABLE 0
#endif

#define C_BG		0x0A0F1A
#define C_SURFACE	0x141E33
#define C_SURFACE_SEL	0x0F3A52
#define C_BORDER	0x26385A
#define C_ACCENT	0x2ED3FF
#define C_TEXT		0xF2F7FF
#define C_DIM		0x8FA6C4

#define CARD_X		44
#define CARD_W		680
#define CARD_H		130
#define CARD_GAP	24
#define CARD_TOP	280

static const char *const labels[3] = {
	"Reboot to Fastboot",
	"Boot to System",
	"Reboot to Recovery",
};

static const char *const descs[3] = {
	"USB / bootloader interface",
	"Start Android normally",
	"Android recovery mode",
};

static void text_center(int cx, int y, int scale, unsigned int fg,
			unsigned int bg, const char *s)
{
	video_draw_text(cx - video_text_width(scale, s) / 2, y, scale,
			fg, bg, s);
}

static void draw_card(int index, int selected)
{
	int y = CARD_TOP + index * (CARD_H + CARD_GAP);
	unsigned int fill = selected ? C_SURFACE_SEL : C_SURFACE;
	unsigned int border = selected ? C_ACCENT : C_BORDER;
	char number[2];

	video_fill_rect(fill, CARD_X, y, CARD_W, CARD_H);
	video_fill_rect(border, CARD_X, y, CARD_W, 3);
	video_fill_rect(border, CARD_X, y + CARD_H - 3, CARD_W, 3);
	video_fill_rect(border, CARD_X, y, 3, CARD_H);
	video_fill_rect(border, CARD_X + CARD_W - 3, y, 3, CARD_H);

	video_fill_rect(border, CARD_X + 26, y + 34, 56, 56);
	number[0] = (char)('1' + index);
	number[1] = '\0';
	video_draw_text(CARD_X + 26 + (56 - 8 * 3) / 2,
			y + 34 + (56 - 16 * 3) / 2, 3,
			selected ? C_BG : C_TEXT, border, number);

	video_draw_text(CARD_X + 106, y + 34, 3,
			selected ? C_ACCENT : C_TEXT, fill, labels[index]);
	video_draw_text(CARD_X + 106, y + 86, 2,
			C_DIM, fill, descs[index]);
}

static int battery_last_percent = -1;
static int battery_last_charging = -1;
static int battery_last_current = -1;
static int battery_last_full = -1;

static int draw_battery_status(int force)
{
	int pct, charging, current, full, w, x, tw;
	char buf[24];

	if (!nova_battery_percent || !nova_charger_online)
		return 0;

	pct = nova_battery_percent();
	charging = nova_charger_online();
	current = nova_charging_current ? nova_charging_current() : 0;
	full = nova_charger_full ? nova_charger_full() : 0;
	if (!force && pct == battery_last_percent &&
	    charging == battery_last_charging &&
	    current == battery_last_current &&
	    full == battery_last_full)
		return 0;

	battery_last_percent = pct;
	battery_last_charging = charging;
	battery_last_current = current;
	battery_last_full = full;

	snprintf(buf, sizeof(buf), "%s %d%%",
		 full ? "FULL" : (charging ? "CHG" : "BAT"), pct);
	w = video_screen_width();
	tw = video_text_width(2, buf);
	x = w - 44 - tw;
	video_fill_rect(C_BG, x - 10, 44, tw + 20, 76);
	video_draw_text(x, 50, 2, charging ? C_ACCENT : C_DIM, C_BG, buf);
	if (current > 0) {
		snprintf(buf, sizeof(buf), "%dmA", current);
		tw = video_text_width(2, buf);
		x = w - 44 - tw;
		video_draw_text(x, 84, 2, C_DIM, C_BG, buf);
	}
	return 1;
}

static void draw_low_battery_warning(void)
{
	int w = video_screen_width();
	char buf[40];
	int mv = nova_battery_mv ? nova_battery_mv() : 0;

	snprintf(buf, sizeof(buf), "LOW BATTERY %dmV - CHARGING", mv);
	video_fill_rect(C_BG, 0, 752, w, 40);
	text_center(w / 2, 760, 2, C_ACCENT, C_BG, buf);
	video_refresh();
}

static int nova_menu_hit(int x, int y)
{
	int i;

	for (i = 0; i < 3; i++) {
		int cy = CARD_TOP + i * (CARD_H + CARD_GAP);
		if (x >= CARD_X && x < CARD_X + CARD_W &&
		    y >= cy && y < cy + CARD_H)
			return i;
	}
	return -1;
}

static void draw_menu(int selected)
{
	int w = video_screen_width();
	int h = video_screen_height();
	int nova_w, lk_w, x;
	int i;

	video_fill_rect(C_BG, 0, 0, w, h);

	nova_w = video_text_width(4, "Nova");
	lk_w = video_text_width(4, "LK");
	x = (w - (nova_w + lk_w)) / 2;
	video_draw_text(x, 50, 4, C_ACCENT, C_BG, "Nova");
	video_draw_text(x + nova_w, 50, 4, C_TEXT, C_BG, "LK");

	text_center(w / 2, 130, 2, C_DIM, C_BG, "BOOT MENU");
	text_center(w / 2, 165, 2, C_DIM, C_BG,
		    "SUPRA M845G  -  MT6589");

	video_fill_rect(C_ACCENT, w / 2 - 60, 220, 120, 4);

	for (i = 0; i < 3; i++)
		draw_card(i, i == selected);

	text_center(w / 2, 800, 2, C_DIM, C_BG,
		    "VOL UP / DOWN: SELECT");
	text_center(w / 2, 840, 2, C_ACCENT, C_BG,
		    "POWER: CONFIRM");
	text_center(w / 2, 940, 2, C_DIM, C_BG,
		    "Developed by Melek Saidani");

	text_center(w / 2, 880, 1, C_DIM, C_BG,
		    "TOUCH: TAP TO SELECT, TAP AGAIN TO CONFIRM");

	draw_battery_status(1);
	video_refresh();
}

void nova_boot_menu(void)
{
	int selected = 1;	/* Boot to System, same default as Nova */
	int prev_up, prev_down, prev_power;
#if NOVA_TOUCH_ENABLE
	int touch_x = 0, touch_y = 0, touch_pressed = 0, touch_prev = 0;
#endif
#if NOVA_MENU_TIMEOUT_MS > 0
	unsigned long start = get_timer(0);
#endif

	g_boot_menu = true;

	if (nova_charger_init)
		nova_charger_init();
	if (nova_battery_mv && nova_battery_mv() < 3450)
		mt65xx_leds_brightness_set(6, 20);
	else if (nova_charger_online && nova_charger_online())
		mt65xx_leds_brightness_set(6, 80);

	draw_menu(selected);

#if NOVA_TOUCH_ENABLE
	nova_touch_init();
#endif

	/* Ignore a key that was already held when the menu appeared. */
	prev_up = mtk_detect_key(MT65XX_MENU_SELECT_KEY) ? 1 : 0;
	prev_down = mtk_detect_key(MT65XX_MENU_OK_KEY) ? 1 : 0;
	prev_power = pmic_detect_powerkey() ? 1 : 0;

	for (;;) {
		int up = mtk_detect_key(MT65XX_MENU_SELECT_KEY) ? 1 : 0;
		int down = mtk_detect_key(MT65XX_MENU_OK_KEY) ? 1 : 0;
		int power = pmic_detect_powerkey() ? 1 : 0;

		if (up && !prev_up) {
			selected = (selected + 2) % 3;
			draw_menu(selected);
		}
		if (down && !prev_down) {
			selected = (selected + 1) % 3;
			draw_menu(selected);
		}
		if (power && !prev_power) {
			if (nova_battery_mv && nova_battery_mv() < 3450)
				draw_low_battery_warning();
			else
				break;
		}

		prev_up = up;
		prev_down = down;
		prev_power = power;

#if NOVA_TOUCH_ENABLE
		if (nova_touch_poll(&touch_x, &touch_y, &touch_pressed) == 0) {
			if (touch_pressed && !touch_prev) {
				int idx = nova_menu_hit(touch_x, touch_y);
				if (idx >= 0) {
					printf("[NOVA] touch: x=%d y=%d idx=%d\n",
					       touch_x, touch_y, idx);
					if (idx == selected)
						break;
					selected = idx;
					draw_menu(selected);
				}
			}
			touch_prev = touch_pressed;
		}
#endif

#if NOVA_MENU_TIMEOUT_MS > 0
		if (get_timer(start) >= NOVA_MENU_TIMEOUT_MS)
			break;
#endif

		if (nova_charger_poll)
			nova_charger_poll();
		if (draw_battery_status(0))
			video_refresh();

		mdelay(20);
	}

	if (selected == 0)
		g_boot_mode = FASTBOOT;
	else if (selected == 2)
		g_boot_mode = RECOVERY_BOOT;
	else
		g_boot_mode = NORMAL_BOOT;

	/* The stock loader will draw its logo next; do not leave the menu
	 * pixels behind on the fastboot or recovery path. */
	video_clear_canvas(C_BG);
}
