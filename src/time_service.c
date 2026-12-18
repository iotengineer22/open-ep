#include "time_service.h"
#include <zephyr/kernel.h>
#include <modem/nrf_modem_lib.h>
#include <modem/lte_lc.h>
#include <date_time.h>
#include <time.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool gnss_time_synced = false;
static int64_t gnss_sync_uptime_ms = 0;
static time_t gnss_jst_epoch = 0;

static bool is_synced = false;

static void date_time_evt_handler(const struct date_time_evt *evt)
{
	switch (evt->type) {
	case DATE_TIME_OBTAINED_MODEM:
		printk("\n======================================================\n");
		printk(">>> [NITZ NOTIFICATION] Date-Time obtained from LTE-M! <<<\n");
		is_synced = true;
		int64_t now_ms;
		if (date_time_now(&now_ms) == 0) {
			time_t jst_sec = (time_t)(now_ms / 1000) + (9 * 3600);
			struct tm tm_info;
			gmtime_r(&jst_sec, &tm_info);
			printk(">>> JST Current Time: %04d/%02d/%02d %02d:%02d:%02d <<<\n",
			       tm_info.tm_year + 1900, tm_info.tm_mon + 1, tm_info.tm_mday,
			       tm_info.tm_hour, tm_info.tm_min, tm_info.tm_sec);
		}
		printk("======================================================\n\n");
		break;
	case DATE_TIME_OBTAINED_NTP:
		printk("\n======================================================\n");
		printk(">>> [TIME SYNC] Date-Time obtained via LTE! <<<\n");
		is_synced = true;
		int64_t ntp_ms;
		if (date_time_now(&ntp_ms) == 0) {
			time_t jst_sec = (time_t)(ntp_ms / 1000) + (9 * 3600);
			struct tm tm_info;
			gmtime_r(&jst_sec, &tm_info);
			printk(">>> JST Current Time: %04d/%02d/%02d %02d:%02d:%02d <<<\n",
			       tm_info.tm_year + 1900, tm_info.tm_mon + 1, tm_info.tm_mday,
			       tm_info.tm_hour, tm_info.tm_min, tm_info.tm_sec);
		}
		printk("======================================================\n\n");
		break;
	case DATE_TIME_NOT_OBTAINED:
		printk("[DATE_TIME] Time NOT obtained\n");
		break;
	default:
		break;
	}
}

/* NITZ sync is invoked sequentially from main() during boot */

int time_service_init(void)
{
	date_time_register_handler(date_time_evt_handler);
	return 0;
}

int time_service_sync_nitz(void)
{
	int err;
	static bool modem_init_done = false;

	if (!modem_init_done) {
		err = nrf_modem_lib_init();
		if (err && err != -EALREADY && err != -1) {
			printk("[NITZ] nrf_modem_lib_init failed: %d\n", err);
			return err;
		}
		modem_init_done = true;
		printk("[NITZ] Modem library ready!\n");
	}

	printk("[NITZ] Connecting to LTE-M network to receive NITZ broadcast...\n");

	err = lte_lc_connect();
	if (err) {
		printk("[NITZ] lte_lc_connect returned: %d\n", err);
	}

	date_time_update_async(date_time_evt_handler);

	printk("[NITZ] Waiting for network standard time...\n");
	int wait_ms = 0;
	while (!date_time_is_valid() && wait_ms < 15000) {
		k_msleep(250);
		wait_ms += 250;
	}

	if (date_time_is_valid()) {
		is_synced = true;
		int64_t now_ms;
		date_time_now(&now_ms);
		time_t jst_sec = (time_t)(now_ms / 1000) + (9 * 3600);
		struct tm tm_info;
		gmtime_r(&jst_sec, &tm_info);
		printk("\n======================================================\n");
		printk(">>> [TIME SYNC SUCCESS] JST Time: %04d/%02d/%02d %02d:%02d:%02d <<<\n",
		       tm_info.tm_year + 1900, tm_info.tm_mon + 1, tm_info.tm_mday,
		       tm_info.tm_hour, tm_info.tm_min, tm_info.tm_sec);
		printk("======================================================\n\n");
		return 0;
	}

	printk("[NITZ] Network time not yet received. Will update when network transmits.\n");
	return -EAGAIN;
}

void time_service_set_gnss_time(int year, int month, int day, int hour, int min, int sec)
{
	struct tm t = {0};
	t.tm_year = year - 1900;
	t.tm_mon = month - 1;
	t.tm_mday = day;
	t.tm_hour = hour;
	t.tm_min = min;
	t.tm_sec = sec;
	t.tm_isdst = -1;

	/* Standard Civil Epoch calculation (days from 1970-01-01) */
	int y = year;
	int m = month;
	int d = day;
	if (m <= 2) {
		y -= 1;
		m += 12;
	}
	int era = (y >= 0 ? y : y - 399) / 400;
	unsigned int yoe = (unsigned int)(y - era * 400);
	unsigned int doy = (153 * (m - 3) + 2) / 5 + d - 1;
	unsigned int doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
	int days = era * 146097 + (int)doe - 719468;
	time_t utc_epoch = (time_t)days * 86400 + hour * 3600 + min * 60 + sec;

	/* Convert UTC to JST (+9 hours) */
	gnss_jst_epoch = utc_epoch + (9 * 3600);
	gnss_sync_uptime_ms = k_uptime_get();
	gnss_time_synced = true;

	time_t cur_jst = gnss_jst_epoch;
	struct tm tm_jst;
	gmtime_r(&cur_jst, &tm_jst);

	printk("\n======================================================\n");
	printk(">>> [GNSS TIME SYNC SUCCESS] Atomic Clock Sync! <<<\n");
	printk(">>> JST Current Time: %04d/%02d/%02d %02d:%02d:%02d <<<\n",
	       tm_jst.tm_year + 1900, tm_jst.tm_mon + 1, tm_jst.tm_mday,
	       tm_jst.tm_hour, tm_jst.tm_min, tm_jst.tm_sec);
	printk("======================================================\n\n");
}
int time_service_get_time(nitz_time_t *out_time)
{
	if (!out_time) return -EINVAL;

	/* 1. Prioritize GNSS Atomic Clock if synced */
	if (gnss_time_synced) {
		int64_t elapsed_sec = (k_uptime_get() - gnss_sync_uptime_ms) / 1000;
		time_t cur_jst = gnss_jst_epoch + elapsed_sec;
		struct tm tm_jst;
		gmtime_r(&cur_jst, &tm_jst);

		out_time->year = tm_jst.tm_year + 1900;
		out_time->month = tm_jst.tm_mon + 1;
		out_time->day = tm_jst.tm_mday;
		out_time->hour = tm_jst.tm_hour;
		out_time->min = tm_jst.tm_min;
		out_time->sec = tm_jst.tm_sec;
		out_time->is_synced = true;
		return 0;
	}

	if (!out_time) return -EINVAL;

	int64_t now_ms;
	if (date_time_is_valid() && date_time_now(&now_ms) == 0) {
		time_t jst_sec = (time_t)(now_ms / 1000) + (9 * 3600);
		struct tm tm_info;
		gmtime_r(&jst_sec, &tm_info);

		out_time->year = tm_info.tm_year + 1900;
		out_time->month = tm_info.tm_mon + 1;
		out_time->day = tm_info.tm_mday;
		out_time->hour = tm_info.tm_hour;
		out_time->min = tm_info.tm_min;
		out_time->sec = tm_info.tm_sec;
		out_time->is_synced = true;
		return 0;
	}

	out_time->year = 2026;
	out_time->month = 10;
	out_time->day = 27;
	out_time->hour = 23;
	out_time->min = 25;
	out_time->sec = 0;
	out_time->is_synced = false;
	return -EAGAIN;
}

bool time_service_is_synced(void)
{
	return gnss_time_synced || is_synced || date_time_is_valid();
}

int time_service_find_upcoming(const full_day_timetable_t *tt,
			       int cur_h, int cur_m,
			       departure_entry_t *out_entries,
			       int max_count)
{
	if (!tt || !out_entries || max_count <= 0) return 0;
	int found = 0;

	/* 1. 当日残り時間（cur_h 〜 23時）をスキャン */
	for (int h = cur_h; h <= 23 && found < max_count; h++) {
		int idx = h - TIMETABLE_START_HOUR;
		if (idx < 0 || idx >= TIMETABLE_HOURS_COUNT) continue;

		const char *min_str = tt->hours[idx].minutes;
		if (!min_str || strcmp(min_str, "--") == 0) continue;

		/* スペース区切りの分をパース */
		const char *p = min_str;
		while (*p && found < max_count) {
			while (*p == ' ') p++;
			if (!*p) break;

			int m = atoi(p);
			while (*p && *p != ' ') p++;

			if (h == cur_h && m < cur_m) {
				continue; /* 過ぎた便はスキップ */
			}

			int diff = (h - cur_h) * 60 + (m - cur_m);
			out_entries[found].hour = h;
			out_entries[found].min = m;
			out_entries[found].diff_min = diff;
			found++;
		}
	}

	/* 2. 終電後の場合は翌朝の始発（05時〜）を補填 */
	if (found < max_count) {
		for (int h = 5; h < cur_h && found < max_count; h++) {
			int idx = h - TIMETABLE_START_HOUR;
			if (idx < 0 || idx >= TIMETABLE_HOURS_COUNT) continue;

			const char *min_str = tt->hours[idx].minutes;
			if (!min_str || strcmp(min_str, "--") == 0) continue;

			const char *p = min_str;
			while (*p && found < max_count) {
				while (*p == ' ') p++;
				if (!*p) break;

				int m = atoi(p);
				while (*p && *p != ' ') p++;

				int diff = (24 - cur_h + h) * 60 + (m - cur_m);
				out_entries[found].hour = h;
				out_entries[found].min = m;
				out_entries[found].diff_min = diff;
				found++;
			}
		}
	}

	return found;
}
