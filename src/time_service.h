#ifndef TIME_SERVICE_H_
#define TIME_SERVICE_H_

#include <stdbool.h>
#include <stdint.h>
#include "station_timetable.h"

typedef struct {
	int year;
	int month;
	int day;
	int hour;
	int min;
	int sec;
	bool is_synced;
} nitz_time_t;

typedef struct {
	int hour;
	int min;
	int diff_min; /* 分（あと何分か） */
} departure_entry_t;

/* モデムライブラリの初期化 */
int time_service_init(void);

/* LTE基地局と接続して標準時刻（NITZ / AT+CCLK）を取得 */
int time_service_sync_nitz(void);

/* NITZを基準に内蔵タイマー（k_uptime）で補正した現在の日本標準時（JST）を取得 */
void time_service_set_gnss_time(int year, int month, int day, int hour, int min, int sec);

int time_service_get_time(nitz_time_t *out_time);

/* NITZ時刻が取得済みかどうか */
bool time_service_is_synced(void);

/* 現在時刻（cur_h, cur_m）以降の直近発車便を時刻表テーブルから検索 */
int time_service_find_upcoming(const full_day_timetable_t *tt,
			       int cur_h, int cur_m,
			       departure_entry_t *out_entries,
			       int max_count);

#endif /* TIME_SERVICE_H_ */
