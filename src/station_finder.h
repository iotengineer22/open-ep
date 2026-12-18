#ifndef STATION_FINDER_H_
#define STATION_FINDER_H_

#include <stdbool.h>

typedef struct {
	const char *name;         /* 例: "SUBWAY MYO-ON-DORI" */
	const char *line;         /* 例: "MEIJO LINE (SUBWAY)" */
	double lat;               /* 緯度 */
	double lon;               /* 経度 */
	const char *dest;         /* 行き先 (例: "KANAYAMA / SAKAE") */
	int interval_min;         /* 運行間隔（分） */
	const char *next_depart;  /* 代表直近便 (例: "08:52") */
} station_t;

/* 愛知・名古屋エリアの駅・停留所データベースの登録件数 */
int station_db_count(void);

/* 現在地(lat, lon)から最も近い駅・停留所を検索して距離(m)とともに返す */
int station_find_nearest(double lat, double lon, station_t *result, double *distance_m);

/* 現在地(lat, lon)から最も近いSRTバス停留所を検索して距離(m)とともに返す */
int station_find_nearest_srt(double lat, double lon, station_t *result, double *distance_m);

/* 2点間の直線距離をメートルで計算 (Haversine formula) */
double calculate_distance_meters(double lat1, double lon1, double lat2, double lon2);

#endif /* STATION_FINDER_H_ */
