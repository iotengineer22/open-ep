#include "station_finder.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define DEG_TO_RAD(deg) ((deg) * (M_PI / 180.0))

/*
 * 名古屋市 主要交通網データベース（プランA）
 * - 地下鉄：主要ターミナル・乗換駅
 * - 名鉄：名古屋市内主要駅
 * - JR：名古屋駅・金山駅
 * - SRT：全8停留所
 * - 基幹バス：主要停留所
 */
static const station_t station_database[] = {
	/* ===================================================================
	 * 1. 地下鉄 主要ターミナル・乗換駅（東山線・名城線・鶴舞線・桜通線）
	 * =================================================================== */
	{
		.name = "地下鉄 名古屋駅",
		.line = "地下鉄 東山線・桜通線",
		.lat = 35.170694,
		.lon = 136.881637,
		.dest = "栄・藤が丘 方面",
		.interval_min = 4,
		.next_depart = "14:48",
	},
	{
		.name = "地下鉄 栄駅",
		.line = "地下鉄 東山線・名城線",
		.lat = 35.169874,
		.lon = 136.908422,
		.dest = "名古屋駅・金山 方面",
		.interval_min = 4,
		.next_depart = "14:50",
	},
	{
		.name = "地下鉄 金山駅",
		.line = "地下鉄 名城線・名港線",
		.lat = 35.143003,
		.lon = 136.901239,
		.dest = "栄・大曽根 方面",
		.interval_min = 5,
		.next_depart = "14:52",
	},
	{
		.name = "地下鉄 伏見駅",
		.line = "地下鉄 東山線・鶴舞線",
		.lat = 35.169371,
		.lon = 136.899042,
		.dest = "赤池・豊田市 方面",
		.interval_min = 5,
		.next_depart = "14:51",
	},
	{
		.name = "地下鉄 今池駅",
		.line = "地下鉄 東山線・桜通線",
		.lat = 35.169722,
		.lon = 136.936667,
		.dest = "栄・名古屋駅 方面",
		.interval_min = 4,
		.next_depart = "14:53",
	},
	{
		.name = "地下鉄 本山駅",
		.line = "地下鉄 東山線・名城線",
		.lat = 35.163611,
		.lon = 136.963889,
		.dest = "藤が丘・八事 方面",
		.interval_min = 5,
		.next_depart = "14:49",
	},
	{
		.name = "地下鉄 藤が丘駅",
		.line = "地下鉄 東山線・リニモ",
		.lat = 35.182500,
		.lon = 137.021944,
		.dest = "栄・名古屋駅 方面",
		.interval_min = 4,
		.next_depart = "14:52",
	},
	{
		.name = "地下鉄 高畑駅",
		.line = "地下鉄 東山線",
		.lat = 35.139444,
		.lon = 136.853611,
		.dest = "名古屋駅・栄 方面",
		.interval_min = 4,
		.next_depart = "14:54",
	},
	{
		.name = "地下鉄 大曽根駅",
		.line = "地下鉄 名城線・ゆとりーと",
		.lat = 35.191667,
		.lon = 136.936944,
		.dest = "栄・金山 方面",
		.interval_min = 6,
		.next_depart = "14:50",
	},
	{
		.name = "地下鉄 八事駅",
		.line = "地下鉄 鶴舞線・名城線",
		.lat = 35.136667,
		.lon = 136.964444,
		.dest = "伏見・本山 方面",
		.interval_min = 5,
		.next_depart = "14:53",
	},
	{
		.name = "地下鉄 御器所駅",
		.line = "地下鉄 鶴舞線・桜通線",
		.lat = 35.149444,
		.lon = 136.934444,
		.dest = "伏見・名古屋駅 方面",
		.interval_min = 5,
		.next_depart = "14:51",
	},
	{
		.name = "地下鉄 新瑞橋駅",
		.line = "地下鉄 名城線・桜通線",
		.lat = 35.117800,
		.lon = 136.937200,
		.dest = "名古屋駅・金山 方面",
		.interval_min = 5,
		.next_depart = "14:52",
	},
	{
		.name = "地下鉄 妙音通駅",
		.line = "地下鉄 名城線",
		.lat = 35.117500,
		.lon = 136.930000,
		.dest = "金山・栄 方面",
		.interval_min = 6,
		.next_depart = "14:48",
	},
	{
		.name = "地下鉄 堀田駅",
		.line = "地下鉄 名城線",
		.lat = 35.115800,
		.lon = 136.922800,
		.dest = "金山・新瑞橋 方面",
		.interval_min = 6,
		.next_depart = "14:51",
	},
	{
		.name = "地下鉄 丸の内駅",
		.line = "地下鉄 鶴舞線・桜通線",
		.lat = 35.174167,
		.lon = 136.897500,
		.dest = "名古屋駅・伏見 方面",
		.interval_min = 5,
		.next_depart = "14:50",
	},
	{
		.name = "地下鉄 久屋大通駅",
		.line = "地下鉄 名城線・桜通線",
		.lat = 35.173611,
		.lon = 136.908056,
		.dest = "栄・名古屋駅 方面",
		.interval_min = 5,
		.next_depart = "14:51",
	},
	{
		.name = "地下鉄 上飯田駅",
		.line = "地下鉄 上飯田線・名鉄小牧線",
		.lat = 35.199722,
		.lon = 136.928889,
		.dest = "犬山・平安通 方面",
		.interval_min = 8,
		.next_depart = "14:55",
	},
	{
		.name = "地下鉄 徳重駅",
		.line = "地下鉄 桜通線",
		.lat = 35.094444,
		.lon = 136.997500,
		.dest = "今池・名古屋駅 方面",
		.interval_min = 6,
		.next_depart = "14:52",
	},

	/* ===================================================================
	 * 2. 名鉄 名古屋市内主要駅（名古屋本線・常滑線・犬山線・瀬戸線）
	 * =================================================================== */
	{
		.name = "名鉄 名鉄名古屋駅",
		.line = "名鉄 本線・犬山線・空港線",
		.lat = 35.168889,
		.lon = 136.883333,
		.dest = "岐阜・犬山・豊橋 方面",
		.interval_min = 3,
		.next_depart = "14:51",
	},
	{
		.name = "名鉄 金山駅",
		.line = "名鉄 名古屋本線",
		.lat = 35.142500,
		.lon = 136.901389,
		.dest = "中部国際空港・豊橋 方面",
		.interval_min = 3,
		.next_depart = "14:53",
	},
	{
		.name = "名鉄 神宮前駅",
		.line = "名鉄 名古屋本線・常滑線",
		.lat = 35.125600,
		.lon = 136.912500,
		.dest = "中部国際空港・太田川 方面",
		.interval_min = 4,
		.next_depart = "14:50",
	},
	{
		.name = "名鉄 堀田駅",
		.line = "名鉄 名古屋本線",
		.lat = 35.116600,
		.lon = 136.918900,
		.dest = "名鉄名古屋 方面（急行）",
		.interval_min = 8,
		.next_depart = "14:54",
	},
	{
		.name = "名鉄 栄町駅",
		.line = "名鉄 瀬戸線",
		.lat = 35.170833,
		.lon = 136.909444,
		.dest = "尾張瀬戸 方面（急行）",
		.interval_min = 6,
		.next_depart = "14:52",
	},
	{
		.name = "名鉄 大曽根駅",
		.line = "名鉄 瀬戸線",
		.lat = 35.191389,
		.lon = 136.936667,
		.dest = "栄町・尾張瀬戸 方面",
		.interval_min = 6,
		.next_depart = "14:54",
	},
	{
		.name = "名鉄 鳴海駅",
		.line = "名鉄 名古屋本線",
		.lat = 35.079722,
		.lon = 136.950556,
		.dest = "金山・名鉄名古屋 方面",
		.interval_min = 6,
		.next_depart = "14:51",
	},

	/* ===================================================================
	 * 3. JR 在来線・新幹線 主要駅
	 * =================================================================== */
	{
		.name = "JR 名古屋駅",
		.line = "東海道新幹線・東海道線・中央線",
		.lat = 35.170500,
		.lon = 136.881500,
		.dest = "東京・新大阪 方面",
		.interval_min = 3,
		.next_depart = "14:58",
	},
	{
		.name = "JR 金山駅",
		.line = "JR 東海道線・中央本線",
		.lat = 35.143333,
		.lon = 136.900833,
		.dest = "名古屋・岐阜・多治見 方面",
		.interval_min = 4,
		.next_depart = "14:50",
	},

	/* ===================================================================
	 * 4. 名古屋SRT 路面公共交通・連節バス（全8停留所）
	 * =================================================================== */
	{
		.name = "SRT 名古屋駅 (15_01)",
		.line = "SRT 東西ルート",
		.lat = 35.169250,
		.lon = 136.884980,
		.dest = "栄・名古屋城 方面",
		.interval_min = 10,
		.next_depart = "14:55",
	},
	{
		.name = "SRT 栄 (11_01)",
		.line = "SRT・東西ルート",
		.lat = 35.169180,
		.lon = 136.908780,
		.dest = "名古屋駅 方面",
		.interval_min = 10,
		.next_depart = "14:49",
	},
	{
		.name = "SRT 名古屋城 (20_01)",
		.line = "SRT 名城公園ルート",
		.lat = 35.181405,
		.lon = 136.897103,
		.dest = "名古屋駅・栄 方面",
		.interval_min = 15,
		.next_depart = "15:02",
	},
	{
		.name = "SRT 納屋橋 (13_01)",
		.line = "SRT 広小路ルート",
		.lat = 35.167860,
		.lon = 136.892940,
		.dest = "栄・名古屋駅 方面",
		.interval_min = 10,
		.next_depart = "14:53",
	},
	{
		.name = "SRT 広小路本町 (12_01)",
		.line = "SRT 広小路ルート",
		.lat = 35.168420,
		.lon = 136.901790,
		.dest = "栄・名古屋駅 方面",
		.interval_min = 10,
		.next_depart = "14:56",
	},
	{
		.name = "SRT 円頓寺 (23_01)",
		.line = "SRT 名城公園ルート",
		.lat = 35.177110,
		.lon = 136.889690,
		.dest = "名古屋駅・栄 方面",
		.interval_min = 15,
		.next_depart = "09:05",
	},
	{
		.name = "SRT 柳橋中央市場 (22_01)",
		.line = "SRT 名城公園ルート",
		.lat = 35.170300,
		.lon = 136.889610,
		.dest = "名古屋城 方面",
		.interval_min = 15,
		.next_depart = "09:30",
	},
	{
		.name = "SRT 名古屋駅桜通口 (14_01)",
		.line = "SRT 東西ルート",
		.lat = 35.171510,
		.lon = 136.886360,
		.dest = "栄・名古屋城 方面",
		.interval_min = 10,
		.next_depart = "09:35",
	},
	{
		.name = "SRT 名古屋駅太閤通口 (21_01)",
		.line = "SRT 東西ルート",
		.lat = 35.170520,
		.lon = 136.880110,
		.dest = "栄 方面",
		.interval_min = 15,
		.next_depart = "09:55",
	},

	/* ===================================================================
	 * 5. 市営バス 基幹バス・主要バスターミナル
	 * =================================================================== */
	{
		.name = "基幹バス 栄バスターミナル",
		.line = "市バス 基幹2号系統",
		.lat = 35.170833,
		.lon = 136.909722,
		.dest = "引山・四軒家 方面",
		.interval_min = 5,
		.next_depart = "14:50",
	},
	{
		.name = "基幹バス 市役所（名古屋城）",
		.line = "市バス 基幹2号系統",
		.lat = 35.181667,
		.lon = 136.908889,
		.dest = "栄・引山 方面",
		.interval_min = 5,
		.next_depart = "14:52",
	},
	{
		.name = "市バス 名古屋駅バスターミナル",
		.line = "名古屋市営バス 各系統",
		.lat = 35.171389,
		.lon = 136.882500,
		.dest = "市内各方面",
		.interval_min = 3,
		.next_depart = "14:50",
	},
};

#define NUM_STATIONS (sizeof(station_database) / sizeof(station_database[0]))

int station_db_count(void)
{
	return (int)NUM_STATIONS;
}

double calculate_distance_meters(double lat1, double lon1, double lat2, double lon2)
{
	double dlat = DEG_TO_RAD(lat2 - lat1);
	double dlon = DEG_TO_RAD(lon2 - lon1);

	double a = sin(dlat / 2.0) * sin(dlat / 2.0) +
		   cos(DEG_TO_RAD(lat1)) * cos(DEG_TO_RAD(lat2)) *
		   sin(dlon / 2.0) * sin(dlon / 2.0);

	double c = 2.0 * atan2(sqrt(a), sqrt(1.0 - a));
	return 6371000.0 * c;
}

int station_find_nearest(double lat, double lon, station_t *result, double *distance_m)
{
	if (!result || NUM_STATIONS == 0) {
		return -1;
	}

	double min_dist = 1e12;
	int min_idx = -1;

	for (size_t i = 0; i < NUM_STATIONS; i++) {
		/* SRTはSW3/SW4専用のため通常鉄道検索からは除外 */
		if (strstr(station_database[i].line, "SRT") || strstr(station_database[i].name, "SRT")) {
			continue;
		}

		double d = calculate_distance_meters(lat, lon,
						    station_database[i].lat,
						    station_database[i].lon);
		if (d < min_dist) {
			min_dist = d;
			min_idx = (int)i;
		}
	}

	if (min_idx >= 0) {
		*result = station_database[min_idx];
		if (distance_m) {
			*distance_m = min_dist;
		}
		return 0;
	}

	return -1;
}

int station_find_nearest_srt(double lat, double lon, station_t *result, double *distance_m)
{
	if (!result || NUM_STATIONS == 0) {
		return -1;
	}

	double min_dist = 1e12;
	int min_idx = -1;

	for (size_t i = 0; i < NUM_STATIONS; i++) {
		if (strstr(station_database[i].line, "SRT") || strstr(station_database[i].name, "SRT")) {
			double d = calculate_distance_meters(lat, lon,
							    station_database[i].lat,
							    station_database[i].lon);
			if (d < min_dist) {
				min_dist = d;
				min_idx = (int)i;
			}
		}
	}

	if (min_idx >= 0) {
		*result = station_database[min_idx];
		if (distance_m) {
			*distance_m = min_dist;
		}
		return 0;
	}

	return -1;
}
