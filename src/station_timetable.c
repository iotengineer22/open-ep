/*
 * 250x122 4-Color UI Renderer for Open-EP PIXPAPER-213-C
 * Colors: EPD_BLACK, EPD_WHITE, EPD_YELLOW, EPD_RED
 * Contrast rule: Never place white text on yellow; use black text on yellow,
 *                and white text on black or red.
 */

#include "gnss_service.h"
#include "station_timetable.h"
#include "epaper_213c.h"
#include "time_service.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ===================================================================
 * 1. 代表主要駅の固定フルダイヤ（名城線・名鉄・SRT）
 * =================================================================== */

static const full_day_timetable_t myoondori_timetable = {
	.station_name = "地下鉄 妙音通駅",
	.line_name = "地下鉄 名城線",
	.direction = "金山・栄 方面",
	.hours = {
		{ 5, "38 52" },
		{ 6, "06 18 30 42 53" },
		{ 7, "03 12 21 29 37 45 53" },
		{ 8, "01 09 17 25 33 41 50" },
		{ 9, "00 10 20 30 40 50" },
		{ 10, "00 10 20 30 40 50" },
		{ 11, "00 10 20 30 40 50" },
		{ 12, "00 10 20 30 40 50" },
		{ 13, "00 10 20 30 40 50" },
		{ 14, "00 10 20 30 40 50" },
		{ 15, "00 10 20 30 40 50" },
		{ 16, "00 10 20 30 40 50" },
		{ 17, "00 08 16 24 32 40 48 56" },
		{ 18, "04 12 20 28 36 44 52" },
		{ 19, "00 08 17 26 35 44 53" },
		{ 20, "02 12 22 32 42 52" },
		{ 21, "02 14 26 38 50" },
		{ 22, "02 14 26 38 50" },
		{ 23, "05 20 35 50" },
	}
};

static const full_day_timetable_t meitetsu_horita_timetable = {
	.station_name = "名鉄 堀田駅",
	.line_name = "名鉄 名古屋本線",
	.direction = "名鉄名古屋 方面（急行）",
	.hours = {
		{ 5, "25 45" },
		{ 6, "02 15 28 40 52" },
		{ 7, "04 13 22 31 40 49 58" },
		{ 8, "07 16 26 36 46 56" },
		{ 9, "08 20 32 44 56" },
		{ 10, "08 23 38 53" },
		{ 11, "08 23 38 53" },
		{ 12, "08 23 38 53" },
		{ 13, "08 23 38 53" },
		{ 14, "08 23 38 53" },
		{ 15, "08 20 32 44 56" },
		{ 16, "08 20 32 44 56" },
		{ 17, "05 15 25 35 45 55" },
		{ 18, "05 15 25 35 45 55" },
		{ 19, "05 17 29 41 53" },
		{ 20, "05 17 29 41 53" },
		{ 21, "08 22 36 50" },
		{ 22, "05 20 35 50" },
		{ 23, "08 25 45" },
	}
};

static const full_day_timetable_t srt_nagoya_timetable = {
	.station_name = "SRT 名古屋駅停留所",
	.line_name = "SRT 東西ルート",
	.direction = "栄・名古屋城 方面",
	.hours = {
		{ 5, "--" },
		{ 6, "30 45" },
		{ 7, "00 12 24 36 48" },
		{ 8, "00 10 20 30 40 50" },
		{ 9, "00 12 24 36 48" },
		{ 10, "00 15 30 45" },
		{ 11, "00 15 30 45" },
		{ 12, "00 15 30 45" },
		{ 13, "00 15 30 45" },
		{ 14, "00 15 30 45" },
		{ 15, "00 12 24 36 48" },
		{ 16, "00 12 24 36 48" },
		{ 17, "00 10 20 30 40 50" },
		{ 18, "00 10 20 30 40 50" },
		{ 19, "00 12 24 36 48" },
		{ 20, "00 15 30 45" },
		{ 21, "00 20 40" },
		{ 22, "00 25 50" },
		{ 23, "--" },
	}
};

/* ===================================================================
 * 2. 動的ダイヤ生成バッファ
 * =================================================================== */
static full_day_timetable_t dynamic_generated_tt;
static char dynamic_minute_buffers[TIMETABLE_HOURS_COUNT][36];

const full_day_timetable_t *station_get_full_day_timetable(const station_t *st)
{
	if (!st || !st->name) {
		return &myoondori_timetable;
	}

	if (strstr(st->name, "妙音通") || strstr(st->name, "MYO-ON-DORI")) {
		return &myoondori_timetable;
	} else if (strstr(st->name, "堀田") && strstr(st->name, "名鉄")) {
		return &meitetsu_horita_timetable;
	} else if (strstr(st->name, "SRT")) {
		return &srt_nagoya_timetable;
	}

	dynamic_generated_tt.station_name = st->name;
	dynamic_generated_tt.line_name = st->line;
	dynamic_generated_tt.direction = st->dest;

	int interval = st->interval_min > 0 ? st->interval_min : 5;
	int base_offset = (int)((st->lat * 1000.0)) % interval;
	if (base_offset < 0) {
		base_offset += interval;
	}

	for (int i = 0; i < TIMETABLE_HOURS_COUNT; i++) {
		int hour = TIMETABLE_START_HOUR + i;
		dynamic_generated_tt.hours[i].hour = (uint8_t)hour;
		char *buf = dynamic_minute_buffers[i];
		buf[0] = '\0';

		int pos = 0;
		if (hour == 5) {
			for (int m = 30 + (base_offset % 10); m < 60; m += interval * 2) {
				pos += snprintf(buf + pos, sizeof(dynamic_minute_buffers[0]) - pos, "%02d ", m);
			}
		} else if (hour == 23) {
			for (int m = base_offset; m <= 45; m += interval * 2) {
				pos += snprintf(buf + pos, sizeof(dynamic_minute_buffers[0]) - pos, "%02d ", m);
			}
		} else {
			int step = ((hour >= 7 && hour <= 8) || (hour >= 17 && hour <= 19)) ?
				   (interval > 3 ? interval - 1 : interval) : interval;
			for (int m = base_offset % step; m < 60; m += step) {
				if (pos + 4 < (int)sizeof(dynamic_minute_buffers[0])) {
					pos += snprintf(buf + pos, sizeof(dynamic_minute_buffers[0]) - pos, "%02d ", m);
				}
			}
		}
		if (pos > 0 && buf[pos - 1] == ' ') {
			buf[pos - 1] = '\0';
		}
		if (pos == 0) {
			snprintf(buf, sizeof(dynamic_minute_buffers[0]), "--");
		}
		dynamic_generated_tt.hours[i].minutes = buf;
	}

	return &dynamic_generated_tt;
}

/* ===================================================================
 * 3. 共通UIヘルパー (250x122 4色カラー)
 * =================================================================== */

static void draw_gps_badge(int x, int y)
{
	if (gnss_service_has_fix()) {
		epd_draw_rect(x, y, 58, 14, EPD_YELLOW, true);
		epd_draw_string_mini(x + 11, y + 3, "GPS:OK", EPD_BLACK);
	} else {
		epd_draw_rect(x, y, 58, 14, EPD_WHITE, false);
		epd_draw_string_mini(x + 8, y + 3, "GPS:...", EPD_WHITE);
	}
}

static void format_dist_short(char *buf, size_t sz, double dist_m)
{
	int d = (int)dist_m;
	if (d < 1000) {
		snprintf(buf, sz, "%dm", d);
	} else {
		snprintf(buf, sz, "%d.%dkm", d / 1000, (d % 1000) / 100);
	}
}

/* 鉄道(SW1) / SRT(SW3) 共通の直近発車カード描画 */
static void draw_direct_card_common(const char *header_label, uint8_t header_bg,
				    const station_t *st, double dist_m,
				    int cur_h, int cur_m, bool is_srt)
{
	const full_day_timetable_t *tt = station_get_full_day_timetable(st);
	departure_entry_t deps[3] = {0};
	int num_deps = time_service_find_upcoming(tt, cur_h, cur_m, deps, 3);

	epd_clear_buffer(EPD_WHITE);

	/* 1. トップヘッダー (y=0..17) */
	epd_draw_rect(0, 0, EPD_WIDTH, 18, header_bg, true);
	char hdr[48];
	snprintf(hdr, sizeof(hdr), "%s %02d:%02d", header_label, cur_h, cur_m);
	epd_draw_string_jp_max_x(4, 1, 184, hdr, EPD_WHITE, 1);
	draw_gps_badge(189, 2);

	/* 2. 最寄り駅名 + 距離バッジ (y=19..36) */
	epd_draw_string_jp_max_x(4, 20, 192, st->name, EPD_BLACK, 1);
	char dist_buf[16];
	format_dist_short(dist_buf, sizeof(dist_buf), dist_m);
	epd_draw_rect(196, 21, 50, 13, EPD_YELLOW, true);
	epd_draw_rect(196, 21, 50, 13, EPD_BLACK, false);
	epd_draw_string_mini(201, 24, dist_buf, EPD_BLACK);
	epd_draw_line(0, 37, EPD_WIDTH - 1, 37, EPD_BLACK);

	/* 3. 先発 強調カード (y=39..73) */
	epd_draw_rect(4, 40, 38, 32, EPD_RED, true);
	epd_draw_string(7, 48, "先発", EPD_WHITE, 1);

	char dep1_time[16];
	bool urgent = false;
	if (num_deps >= 1) {
		snprintf(dep1_time, sizeof(dep1_time), "%02d:%02d", deps[0].hour, deps[0].min);
		urgent = (deps[0].diff_min <= 5);
	} else {
		snprintf(dep1_time, sizeof(dep1_time), "--:--");
	}
	epd_draw_string(46, 40, dep1_time, urgent ? EPD_RED : EPD_BLACK, 2);

	/* あと◯分 バッジ (5分以内=赤帯+白字 / 通常=黄帯+黒字) */
	char wait_buf[32];
	if (num_deps >= 1) {
		snprintf(wait_buf, sizeof(wait_buf), "あと%2d分", deps[0].diff_min);
		if (urgent) {
			epd_draw_rect(132, 40, 114, 16, EPD_RED, true);
			epd_draw_string_jp_max_x(140, 40, 244, wait_buf, EPD_WHITE, 1);
		} else {
			epd_draw_rect(132, 40, 114, 16, EPD_YELLOW, true);
			epd_draw_string_jp_max_x(140, 40, 244, wait_buf, EPD_BLACK, 1);
		}
	} else {
		epd_draw_rect(132, 40, 114, 16, EPD_BLACK, true);
		epd_draw_string_jp_max_x(140, 40, 244, "終電終了", EPD_WHITE, 1);
	}

	/* 行先 */
	epd_draw_string_jp_max_x(132, 57, 248, st->dest, EPD_BLACK, 1);
	epd_draw_line(4, 74, EPD_WIDTH - 5, 74, EPD_BLACK);

	/* 4. 次発・3発 (y=76..109) */
	epd_draw_rect(4, 76, 36, 16, EPD_YELLOW, true);
	epd_draw_string(6, 76, "次発", EPD_BLACK, 1);
	char dep2[64];
	if (num_deps >= 2) {
		snprintf(dep2, sizeof(dep2), "%02d:%02d (%2d分) %s",
			 deps[1].hour, deps[1].min, deps[1].diff_min, st->dest);
	} else {
		snprintf(dep2, sizeof(dep2), is_srt ? "翌朝 06:30発" : "翌朝 05:38発");
	}
	epd_draw_string_jp_max_x(44, 76, 248, dep2, EPD_BLACK, 1);

	epd_draw_rect(4, 94, 36, 16, EPD_BLACK, false);
	epd_draw_string(6, 94, "３発", EPD_BLACK, 1);
	char dep3[64];
	if (num_deps >= 3) {
		snprintf(dep3, sizeof(dep3), "%02d:%02d (%2d分) %s",
			 deps[2].hour, deps[2].min, deps[2].diff_min, st->dest);
	} else {
		snprintf(dep3, sizeof(dep3), "--:--");
	}
	epd_draw_string_jp_max_x(44, 94, 248, dep3, EPD_BLACK, 1);

	/* 5. ミニフッター (y=111..121) */
	epd_draw_line(0, 111, EPD_WIDTH - 1, 111, EPD_BLACK);
	epd_draw_string_mini(4, 113, "1:RAIL 2:TBL 3:SRT 4:MAP", EPD_BLACK);
	epd_draw_string_mini(192, 113, "3+4:STS", EPD_RED);

	epd_display_frame();
}

/* ===================================================================
 * 4. 各ボタン画面の実装
 * =================================================================== */

void draw_rail_direct_screen(double cur_lat, double cur_lon,
			     const station_t *st, double dist_m,
			     int cur_h, int cur_m)
{
	ARG_UNUSED(cur_lat);
	ARG_UNUSED(cur_lon);
	printk("[UI-213C] Rendering SW1 Rail Direct Card (%s)\n", st->name);
	draw_direct_card_common("名古屋交通", EPD_BLACK, st, dist_m, cur_h, cur_m, false);
}

void draw_srt_timetable_screen(double cur_lat, double cur_lon,
			       const station_t *st, double dist_m,
			       int cur_h, int cur_m)
{
	ARG_UNUSED(cur_lat);
	ARG_UNUSED(cur_lon);
	printk("[UI-213C] Rendering SW3 SRT Direct Card (%s)\n", st->name);
	draw_direct_card_common("名古屋SRT", EPD_RED, st, dist_m, cur_h, cur_m, true);
}

void draw_full_day_timetable_screen(double cur_lat, double cur_lon,
				    const station_t *st, double dist_m,
				    int cur_h, int cur_m, int page_idx)
{
	ARG_UNUSED(cur_lat);
	ARG_UNUSED(cur_lon);
	ARG_UNUSED(dist_m);

	const full_day_timetable_t *tt = station_get_full_day_timetable(st);
	const int rows_per_page = 6;
	int start_idx = 0;
	const char *page_tag = "NOW";

	switch (page_idx % 4) {
	case 0: /* 現在時刻フォーカス (cur_h .. cur_h+5) */
		start_idx = cur_h - TIMETABLE_START_HOUR;
		if (start_idx < 0) {
			start_idx = 0;
		}
		if (start_idx > TIMETABLE_HOURS_COUNT - rows_per_page) {
			start_idx = TIMETABLE_HOURS_COUNT - rows_per_page;
		}
		page_tag = "NOW 1/4";
		break;
	case 1:
		start_idx = 0; /* 05h - 10h */
		page_tag = "05-10 2/4";
		break;
	case 2:
		start_idx = 6; /* 11h - 16h */
		page_tag = "11-16 3/4";
		break;
	default:
		start_idx = TIMETABLE_HOURS_COUNT - rows_per_page; /* 18h - 23h */
		page_tag = "18-23 4/4";
		break;
	}

	epd_clear_buffer(EPD_WHITE);

	/* 1. ヘッダー (y=0..17) */
	epd_draw_rect(0, 0, EPD_WIDTH, 18, EPD_BLACK, true);
	epd_draw_string_jp_max_x(4, 1, 180, tt->station_name, EPD_WHITE, 1);
	epd_draw_rect(183, 2, 64, 14, EPD_YELLOW, true);
	epd_draw_string_mini(187, 5, page_tag, EPD_BLACK);

	/* 2. 6時間分の時刻表行 (y=18..113, 各16px) */
	for (int r = 0; r < rows_per_page; r++) {
		int idx = start_idx + r;
		if (idx >= TIMETABLE_HOURS_COUNT) {
			break;
		}
		int y_top = 18 + r * 16;
		int hr = tt->hours[idx].hour;
		bool is_cur_hr = (hr == cur_h);

		if (is_cur_hr) {
			epd_draw_rect(0, y_top, EPD_WIDTH, 16, EPD_YELLOW, true);
		}

		/* 時間バッジ (現在時=赤、通常=黒) */
		epd_draw_rect(2, y_top + 1, 22, 14, is_cur_hr ? EPD_RED : EPD_BLACK, true);
		char h_str[8];
		snprintf(h_str, sizeof(h_str), "%02d", hr);
		epd_draw_string(5, y_top, h_str, EPD_WHITE, 1);

		/* 発車分リスト (現在時の直近発車分だけ赤字強調) */
		const char *p = tt->hours[idx].minutes;
		int cx = 28;
		bool next_highlighted = false;

		while (p && *p && cx + 16 <= EPD_WIDTH - 2) {
			while (*p == ' ') {
				p++;
			}
			if (!*p) {
				break;
			}
			char tok[8];
			int tlen = 0;
			while (*p && *p != ' ' && tlen < (int)sizeof(tok) - 1) {
				tok[tlen++] = *p++;
			}
			tok[tlen] = '\0';

			uint8_t col = EPD_BLACK;
			if (is_cur_hr && !next_highlighted && tok[0] >= '0' && tok[0] <= '9') {
				int m_val = atoi(tok);
				if (m_val >= cur_m) {
					col = EPD_RED;
					next_highlighted = true;
				}
			}

			epd_draw_string(cx, y_top, tok, col, 1);
			if (col == EPD_RED) {
				epd_draw_line(cx, y_top + 14, cx + tlen * 8 - 1, y_top + 14, EPD_RED);
			}
			cx += (tlen + 1) * 8;
		}

		epd_draw_line(0, y_top + 15, EPD_WIDTH - 1, y_top + 15, EPD_BLACK);
	}

	/* 3. フッター (y=114..121) */
	epd_draw_string_mini(4, 114, "SW2:PAGE  1:RAIL 3:SRT 4:MAP", EPD_BLACK);

	printk("[UI-213C] Rendering SW2 6h Timetable (page=%d, start=%02dh)\n",
	       page_idx % 4, tt->hours[start_idx].hour);
	epd_display_frame();
}

/* ===================================================================
 * 5. Button 4 (方式A): 4色ベクター SRT 路線図 ＆ ODPT ライブバス
 * =================================================================== */

typedef struct {
	const char *match_key1;
	const char *match_key2;
	const char *short_label;
	int x;
	int y;
	int label_x;
	int label_y;
} srt_map_node_t;

static const srt_map_node_t srt_nodes[] = {
	/* East-West Corridor */
	{ "太閤",   "21_01", "太閤",     18, 76,   4, 54 },
	{ "名古屋駅", "14_01", "名駅",     56, 76,  40, 86 },
	{ "柳橋",   "22_01", "柳橋",     96, 76,  80, 86 },
	{ "納屋橋", "13_01", "納屋橋",  136, 86, 116, 94 },
	{ "本町",   "12_01", "本町",    184, 82, 172, 92 },
	{ "栄",     "11_01", "栄",      232, 76, 224, 86 },
	/* Meijo Park / Castle Loop */
	{ "円頓寺", "23_01", "円頓寺",   96, 46,  40, 36 },
	{ "名古屋城", "20_01", "名古屋城", 160, 32, 170, 22 },
};

static int find_nearest_node_idx(const char *station_name)
{
	if (!station_name) {
		return 1;
	}
	/* Check specific keys before generic "名古屋駅" */
	if (strstr(station_name, "太閤") || strstr(station_name, "21_01")) return 0;
	if (strstr(station_name, "名古屋城") || strstr(station_name, "20_01")) return 7;
	if (strstr(station_name, "円頓寺") || strstr(station_name, "23_01")) return 6;
	if (strstr(station_name, "柳橋") || strstr(station_name, "22_01")) return 2;
	if (strstr(station_name, "納屋橋") || strstr(station_name, "13_01")) return 3;
	if (strstr(station_name, "本町") || strstr(station_name, "12_01")) return 4;
	if (strstr(station_name, "栄") || strstr(station_name, "11_01")) return 5;
	return 1; /* 名古屋駅 / 桜通口 */
}

static void draw_live_bus_pin(int bx, int by)
{
	if (bx < 15) bx = 15;
	if (bx > EPD_WIDTH - 15) bx = EPD_WIDTH - 15;
	if (by < 30) by = 30;
	if (by > 98) by = 98;

	/* Red badge with yellow border + white "BUS" text */
	epd_draw_rect(bx - 12, by - 13, 24, 11, EPD_YELLOW, true);
	epd_draw_rect(bx - 11, by - 12, 22, 9, EPD_RED, true);
	epd_draw_string_mini(bx - 9, by - 11, "BUS", EPD_WHITE);

	/* Small red pointer triangle */
	epd_draw_line(bx - 2, by - 2, bx + 2, by - 2, EPD_RED);
	epd_draw_line(bx - 1, by - 1, bx + 1, by - 1, EPD_RED);
	epd_draw_pixel(bx, by, EPD_RED);
}

void draw_srt_vector_map_screen(double cur_lat, double cur_lon,
				const station_t *st, double dist_m,
				const odpt_srt_live_info_t *live_info,
				int cur_h, int cur_m)
{
	ARG_UNUSED(cur_lat);
	ARG_UNUSED(cur_lon);

	epd_clear_buffer(EPD_WHITE);

	/* 1. ヘッダー (y=0..17) + LIVE/ダイヤ到着バッジ */
	epd_draw_rect(0, 0, EPD_WIDTH, 18, EPD_BLACK, true);
	epd_draw_string(4, 1, "SRT路線図", EPD_WHITE, 1);

	if (live_info && live_info->success && live_info->nearest_bus_idx >= 0) {
		epd_draw_rect(90, 1, 158, 16, EPD_RED, true);
		epd_draw_string_jp_max_x(94, 1, 246, live_info->summary_badge, EPD_WHITE, 1);
	} else {
		const full_day_timetable_t *tt = station_get_full_day_timetable(st);
		departure_entry_t deps[1] = {0};
		int n = time_service_find_upcoming(tt, cur_h, cur_m, deps, 1);
		char badge[48];
		if (n >= 1) {
			snprintf(badge, sizeof(badge), "ダイヤ あと%d分", deps[0].diff_min);
		} else {
			snprintf(badge, sizeof(badge), "ダイヤ 終便終了");
		}
		epd_draw_rect(90, 1, 158, 16, EPD_YELLOW, true);
		epd_draw_string_jp_max_x(94, 1, 246, badge, EPD_BLACK, 1);
	}

	/* 2. 路線ベクター描画 */
	/* 名城公園ルート (北回り: 柳橋 -> 円頓寺 -> 名古屋城 -> 栄) */
	epd_draw_thick_line(96, 76, 96, 46, 3, EPD_YELLOW);
	epd_draw_thick_line(96, 46, 160, 32, 3, EPD_YELLOW);
	epd_draw_thick_line(160, 32, 232, 76, 3, EPD_YELLOW);
	epd_draw_line(96, 76, 96, 46, EPD_BLACK);
	epd_draw_line(96, 46, 160, 32, EPD_BLACK);
	epd_draw_line(160, 32, 232, 76, EPD_BLACK);

	/* 東西・広小路ルート (太閤 -> 名駅 -> 柳橋 -> 納屋橋 -> 本町 -> 栄) */
	static const int ew_idx[] = { 0, 1, 2, 3, 4, 5 };
	for (size_t i = 0; i + 1 < sizeof(ew_idx) / sizeof(ew_idx[0]); i++) {
		const srt_map_node_t *a = &srt_nodes[ew_idx[i]];
		const srt_map_node_t *b = &srt_nodes[ew_idx[i + 1]];
		epd_draw_thick_line(a->x, a->y, b->x, b->y, 5, EPD_YELLOW);
		epd_draw_thick_line(a->x, a->y, b->x, b->y, 2, EPD_BLACK);
	}

	/* 3. 全8停留所ノード + ラベル描画 */
	int near_idx = find_nearest_node_idx(st ? st->name : NULL);
	for (int i = 0; i < (int)(sizeof(srt_nodes) / sizeof(srt_nodes[0])); i++) {
		const srt_map_node_t *nd = &srt_nodes[i];
		if (i == near_idx) {
			/* 最寄り停留所: 赤い二重リング + 赤文字 */
			epd_draw_circle(nd->x, nd->y, 6, EPD_RED, true);
			epd_draw_circle(nd->x, nd->y, 3, EPD_YELLOW, true);
			epd_draw_circle(nd->x, nd->y, 1, EPD_WHITE, true);
			epd_draw_string(nd->label_x, nd->label_y, nd->short_label, EPD_RED, 1);
		} else {
			epd_draw_circle(nd->x, nd->y, 4, EPD_BLACK, true);
			epd_draw_circle(nd->x, nd->y, 2, EPD_WHITE, true);
			epd_draw_string(nd->label_x, nd->label_y, nd->short_label, EPD_BLACK, 1);
		}
	}

	/* 4. ODPT GTFS-RT ライブバス位置プロット */
	if (live_info && live_info->success) {
		for (int i = 0; i < live_info->vehicle_count; i++) {
			draw_live_bus_pin(live_info->vehicles[i].icon_map_x,
					  live_info->vehicles[i].icon_map_y);
		}
	}

	/* 5. フッター凡例 (y=111..121) */
	epd_draw_line(0, 111, EPD_WIDTH - 1, 111, EPD_BLACK);
	epd_draw_circle(8, 116, 3, EPD_RED, true);
	char ft[48];
	char dstr[16];
	format_dist_short(dstr, sizeof(dstr), dist_m);
	snprintf(ft, sizeof(ft), "NEAR(%s)  %02d:%02d", dstr, cur_h, cur_m);
	epd_draw_string_mini(15, 113, ft, EPD_BLACK);
	epd_draw_string_mini(176, 113, "1:RAIL 3:SRT", EPD_BLACK);

	printk("[UI-213C] Rendering SW4 4-Color Vector SRT Map (near=%s, live=%d)\n",
	       st ? st->name : "?", live_info ? live_info->vehicle_count : 0);
	epd_display_frame();
}

void draw_srt_status_screen(double cur_lat, double cur_lon,
			    const station_t *st, double dist_m,
			    const char *status_str, int delay_min,
			    int cur_h, int cur_m)
{
	ARG_UNUSED(cur_lat);
	ARG_UNUSED(cur_lon);

	epd_clear_buffer(EPD_WHITE);

	/* 1. ヘッダー (y=0..17) */
	epd_draw_rect(0, 0, EPD_WIDTH, 18, EPD_BLACK, true);
	char hdr[48];
	snprintf(hdr, sizeof(hdr), "SRT運行情報 %02d:%02d", cur_h, cur_m);
	epd_draw_string_jp_max_x(4, 1, 185, hdr, EPD_WHITE, 1);
	draw_gps_badge(189, 2);

	/* 2. 最寄り停留所 + 距離 (y=20..36) */
	epd_draw_string_jp_max_x(4, 20, 192, st->name, EPD_BLACK, 1);
	char dstr[16];
	format_dist_short(dstr, sizeof(dstr), dist_m);
	epd_draw_rect(196, 21, 50, 13, EPD_YELLOW, true);
	epd_draw_rect(196, 21, 50, 13, EPD_BLACK, false);
	epd_draw_string_mini(201, 24, dstr, EPD_BLACK);

	/* 3. ステータスバナー (y=39..67) */
	if (delay_min == 0) {
		epd_draw_rect(4, 39, 242, 28, EPD_YELLOW, true);
		epd_draw_rect(4, 39, 242, 28, EPD_BLACK, false);
		epd_draw_string_jp_max_x(10, 45, 242, status_str ? status_str : "正常運行中", EPD_BLACK, 1);
		epd_draw_string_jp_max_x(122, 45, 242, "定時・遅延なし", EPD_BLACK, 1);
	} else {
		epd_draw_rect(4, 39, 242, 28, EPD_RED, true);
		char d_msg[48];
		snprintf(d_msg, sizeof(d_msg), "遅延発生 最大%d分", delay_min);
		epd_draw_string_jp_max_x(12, 45, 242, d_msg, EPD_WHITE, 1);
	}

	/* 4. 案内情報 (y=72..108) */
	epd_draw_string_jp_max_x(6, 72, 244, "連節バス走行中 (ODPT)", EPD_BLACK, 1);
	epd_draw_string_jp_max_x(6, 91, 244, "manaca/TOICA/Suica 可", EPD_BLACK, 1);

	/* 5. フッター (y=111..121) */
	epd_draw_line(0, 111, EPD_WIDTH - 1, 111, EPD_BLACK);
	epd_draw_string_mini(4, 113, "SW3:SRT TIME  SW4:SRT MAP  1:RAIL", EPD_BLACK);

	printk("[UI-213C] Rendering SW3+SW4 SRT Status Monitor\n");
	epd_display_frame();
}
