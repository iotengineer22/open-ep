/*
 * Copyright (c) 2026 Smart Transit Device Project
 * ODPT GTFS-RT Live Bus Tracking Service for nRF9151
 */

#ifndef ODPT_SERVICE_H_
#define ODPT_SERVICE_H_

#include <stdbool.h>
#include <stdint.h>

#define ODPT_MAX_VEHICLES 4

typedef struct {
	char vehicle_id[16];
	char label[16];
	float latitude;
	float longitude;
	float bearing;
	int stop_sequence;
	int current_status; /* 0: INCOMING_AT, 1: STOPPED_AT, 2: IN_TRANSIT_TO */
	char trip_id[64];
	char status_text[48];  /* e.g. "柳橋付近を走行中" */
	int est_minutes_away;  /* 到着予想分 (自駅基準) */
	int icon_map_x;        /* 地図上のX座標 (0..399) */
	int icon_map_y;        /* 地図上のY座標 (0..299) */
	double dist_to_station_m;
} odpt_vehicle_t;

typedef struct {
	bool success;
	int vehicle_count;
	odpt_vehicle_t vehicles[ODPT_MAX_VEHICLES];
	int nearest_bus_idx;    /* 最も自停留所に近いバスのインデックス (-1 if none) */
	char summary_badge[64]; /* 例: "LIVE: あと3分 (柳橋接近)" */
} odpt_srt_live_info_t;

/* Root CA証明書をモデムに登録 */
int odpt_service_init(void);

/* ODPT GTFS-RT VehiclePosition を取得して最寄り停留所との位置関係を解析 */
int odpt_service_fetch_vehicle_positions(double cur_lat, double cur_lon,
					const char *station_name,
					odpt_srt_live_info_t *out_info);

#endif /* ODPT_SERVICE_H_ */
