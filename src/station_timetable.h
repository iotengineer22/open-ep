#ifndef STATION_TIMETABLE_H_
#define STATION_TIMETABLE_H_

#include "station_finder.h"
#include "odpt_service.h"
#include <stdint.h>

#define TIMETABLE_START_HOUR  5
#define TIMETABLE_END_HOUR    23
#define TIMETABLE_HOURS_COUNT (TIMETABLE_END_HOUR - TIMETABLE_START_HOUR + 1)

/* 1時間あたりの発車分リスト (例: "04 16 28 40 52") */
typedef struct {
	uint8_t hour;
	const char *minutes;
} hourly_sched_t;

/* 駅ごとの1日（始発〜終電）時刻表データ */
typedef struct {
	const char *station_name;
	const char *line_name;
	const char *direction;
	hourly_sched_t hours[TIMETABLE_HOURS_COUNT];
} full_day_timetable_t;

/* 最寄り駅に対応する1日時刻表を取得 */
const full_day_timetable_t *station_get_full_day_timetable(const station_t *st);

/* Button 1: 最寄り駅 直近発車カード (250x122 4色カラー) */
void draw_rail_direct_screen(double cur_lat, double cur_lon,
			     const station_t *st, double dist_m,
			     int cur_h, int cur_m);

/* Button 2: 最寄り駅 6時間フォーカス時刻表 (page: 0=現在+5h, 1=05-10, 2=11-16, 3=17-22/23) */
void draw_full_day_timetable_screen(double cur_lat, double cur_lon,
				    const station_t *st, double dist_m,
				    int cur_h, int cur_m, int page_idx);

/* Button 3: 最寄りSRT停留所 直近発車カード (250x122 4色カラー・赤ヘッダー) */
void draw_srt_timetable_screen(double cur_lat, double cur_lon,
			       const station_t *st, double dist_m,
			       int cur_h, int cur_m);

/* Button 4: 4色ベクターSRT路線図 ＆ ODPT GTFS-RT ライブバス表示 (方式A) */
void draw_srt_vector_map_screen(double cur_lat, double cur_lon,
				const station_t *st, double dist_m,
				const odpt_srt_live_info_t *live_info,
				int cur_h, int cur_m);

/* SW3+SW4: 最寄りSRT 運行情報・遅延モニタ (250x122 4色カラー) */
void draw_srt_status_screen(double cur_lat, double cur_lon,
			    const station_t *st, double dist_m,
			    const char *status_str, int delay_min,
			    int cur_h, int cur_m);

#endif /* STATION_TIMETABLE_H_ */
