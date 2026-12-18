/*
 * Copyright (c) 2026 Smart Transit Device Project
 * ODPT GTFS-RT Live Bus Tracking Service for nRF9151
 */

#include "odpt_service.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#include <zephyr/kernel.h>
#include <zephyr/net/socket.h>
#include <zephyr/net/tls_credentials.h>
#include <modem/modem_key_mgmt.h>
#include <modem/lte_lc.h>

#define ODPT_HOSTNAME "api-public.odpt.org"
#define ODPT_PORT "443"
#define ODPT_PATH "/api/v4/gtfs/realtime/odpt_NagoyaHousingCityPlanningBureau_NagoyaSRT_AllLines_vehicle"

#define TLS_SEC_TAG 42
#define RECV_BUF_SIZE 2048

/* Root CA Certificate (AAA Certificate Services) */
static const char odpt_ca_cert[] = {
	#include "odpt_root_ca.pem.inc"
};

int odpt_service_init(void)
{
	int err;
	bool exists = false;

	err = modem_key_mgmt_exists(TLS_SEC_TAG, MODEM_KEY_MGMT_CRED_TYPE_CA_CHAIN, &exists);
	if (err == 0 && exists) {
		printk("[ODPT] Root CA (sec_tag %d) already provisioned.\n", TLS_SEC_TAG);
		return 0;
	}

	printk("[ODPT] Writing ODPT Root CA to modem (sec_tag %d)...\n", TLS_SEC_TAG);
	err = modem_key_mgmt_write(TLS_SEC_TAG,
				   MODEM_KEY_MGMT_CRED_TYPE_CA_CHAIN,
				   odpt_ca_cert,
				   sizeof(odpt_ca_cert));
	if (err) {
		printk("[ODPT] Failed to write Root CA: %d\n", err);
		return err;
	}

	printk("[ODPT] Root CA provisioned successfully.\n");
	return 0;
}

static double haversine_dist(double lat1, double lon1, double lat2, double lon2)
{
	double r = 6371000.0;
	double phi1 = lat1 * M_PI / 180.0;
	double phi2 = lat2 * M_PI / 180.0;
	double dphi = (lat2 - lat1) * M_PI / 180.0;
	double dlam = (lon2 - lon1) * M_PI / 180.0;

	double a = sin(dphi / 2.0) * sin(dphi / 2.0) +
		   cos(phi1) * cos(phi2) *
		   sin(dlam / 2.0) * sin(dlam / 2.0);
	double c = 2.0 * atan2(sqrt(a), sqrt(1.0 - a));

	return r * c;
}

/* Parse VehiclePositions binary protobuf directly */
static int parse_gtfs_protobuf(const uint8_t *data, size_t len,
			       double cur_lat, double cur_lon,
			       const char *station_name,
			       odpt_srt_live_info_t *out_info)
{
	out_info->vehicle_count = 0;
	out_info->nearest_bus_idx = -1;

	/* Scan for 0x0D (Tag 1, 32-bit float latitude) and 0x15 (Tag 2, 32-bit float longitude) */
	for (size_t i = 0; i + 10 < len && out_info->vehicle_count < ODPT_MAX_VEHICLES; i++) {
		if (data[i] == 0x0d && data[i + 5] == 0x15) {
			float lat = 0.0f;
			float lon = 0.0f;
			memcpy(&lat, &data[i + 1], sizeof(float));
			memcpy(&lon, &data[i + 6], sizeof(float));

			/* Check valid Nagoya area range */
			if (lat > 35.0f && lat < 35.3f && lon > 136.7f && lon < 137.1f) {
				odpt_vehicle_t *v = &out_info->vehicles[out_info->vehicle_count];
				memset(v, 0, sizeof(*v));
				v->latitude = lat;
				v->longitude = lon;
				v->bearing = 0.0f;
				if (i + 15 < len && data[i + 10] == 0x1d) {
					memcpy(&v->bearing, &data[i + 11], sizeof(float));
				}

				v->dist_to_station_m = haversine_dist(cur_lat, cur_lon, (double)lat, (double)lon);

				/* Project real GPS coordinates onto 250x122 SRT vector map canvas
				 * Lon: 136.8801 (Taiko) .. 136.9088 (Sakae) -> x: 18 .. 232
				 * Lat: 35.1678 (Nayabashi) .. 35.1814 (Castle) -> y: 86 .. 32
				 */
				double norm_x = ((double)lon - 136.8801) / (136.9088 - 136.8801);
				double norm_y = ((double)lat - 35.1678) / (35.1814 - 35.1678);
				int mx = (int)(18.0 + norm_x * 214.0);
				int my = (int)(86.0 - norm_y * 54.0);

				if (mx < 16) mx = 16;
				if (mx > 234) mx = 234;
				if (my < 28) my = 28;
				if (my > 96) my = 96;

				v->icon_map_x = mx;
				v->icon_map_y = my;

				if (v->dist_to_station_m < 120.0) {
					v->est_minutes_away = 0;
					snprintf(v->status_text, sizeof(v->status_text), "停車中 (直近)");
				} else {
					v->est_minutes_away = (int)(v->dist_to_station_m / 250.0) + 1;
					if ((double)lon < cur_lon) {
						snprintf(v->status_text, sizeof(v->status_text), "西側から接近中");
					} else {
						snprintf(v->status_text, sizeof(v->status_text), "東方面走行中");
					}
				}

				printk("[ODPT] Vehicle %d: Pos(%.5f, %.5f), Dist: %.0fm, Map(%d, %d), Est: %d min\n",
				       out_info->vehicle_count, lat, lon, v->dist_to_station_m,
				       v->icon_map_x, v->icon_map_y, v->est_minutes_away);

				out_info->vehicle_count++;
				i += 15; /* skip to next */
			}
		}
	}

	if (out_info->vehicle_count > 0) {
		/* Find nearest vehicle */
		int best_idx = 0;
		double min_dist = out_info->vehicles[0].dist_to_station_m;
		for (int k = 1; k < out_info->vehicle_count; k++) {
			if (out_info->vehicles[k].dist_to_station_m < min_dist) {
				min_dist = out_info->vehicles[k].dist_to_station_m;
				best_idx = k;
			}
		}
		out_info->nearest_bus_idx = best_idx;
		odpt_vehicle_t *best_v = &out_info->vehicles[best_idx];

		if (best_v->est_minutes_away == 0) {
			snprintf(out_info->summary_badge, sizeof(out_info->summary_badge),
				 "LIVE: 停車中 (至近)");
		} else {
			snprintf(out_info->summary_badge, sizeof(out_info->summary_badge),
				 "LIVE: あと%d分 (接近中)", best_v->est_minutes_away);
		}
		out_info->success = true;
	} else {
		out_info->success = false;
	}

	return 0;
}

int odpt_service_fetch_vehicle_positions(double cur_lat, double cur_lon,
					const char *station_name,
					odpt_srt_live_info_t *out_info)
{
	int err;
	int fd = -1;
	struct addrinfo *res = NULL;
	struct addrinfo hints = {
		.ai_family = AF_INET,
		.ai_socktype = SOCK_STREAM,
	};
	sec_tag_t sec_tag_list[] = { TLS_SEC_TAG };
	char recv_buf[RECV_BUF_SIZE];
	int total_bytes = 0;

	memset(out_info, 0, sizeof(*out_info));

	printk("\n======================================================\n");
	printk("  [ODPT] Fetching Live SRT Bus Positions (GTFS-RT)\n");
	printk("  Host: %s, Path: %s\n", ODPT_HOSTNAME, ODPT_PATH);
	printk("======================================================\n");

	err = getaddrinfo(ODPT_HOSTNAME, ODPT_PORT, &hints, &res);
	if (err) {
		printk("[ODPT] DNS lookup failed: %d\n", err);
		return err;
	}

	fd = socket(AF_INET, SOCK_STREAM, IPPROTO_TLS_1_2);
	if (fd < 0) {
		printk("[ODPT] TLS socket create failed: %d\n", errno);
		freeaddrinfo(res);
		return -errno;
	}

	/* Socket timeouts to avoid freezing (4s) */
	struct timeval timeout = {
		.tv_sec = 4,
		.tv_usec = 0,
	};
	setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
	setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout));

	err = setsockopt(fd, SOL_TLS, TLS_SEC_TAG_LIST, sec_tag_list, sizeof(sec_tag_list));
	if (err) {
		printk("[ODPT] setsockopt SEC_TAG_LIST failed: %d\n", errno);
		goto clean_up;
	}

	int verify = 2; /* REQUIRED */
	err = setsockopt(fd, SOL_TLS, TLS_PEER_VERIFY, &verify, sizeof(verify));
	if (err) {
		printk("[ODPT] setsockopt TLS_PEER_VERIFY failed: %d\n", errno);
		goto clean_up;
	}

	err = setsockopt(fd, SOL_TLS, TLS_HOSTNAME, ODPT_HOSTNAME, strlen(ODPT_HOSTNAME));
	if (err) {
		printk("[ODPT] setsockopt TLS_HOSTNAME failed: %d\n", errno);
		goto clean_up;
	}

	printk("[ODPT] Connecting via HTTPS to %s:443...\n", ODPT_HOSTNAME);
	err = connect(fd, res->ai_addr, sizeof(struct sockaddr_in));
	if (err) {
		printk("[ODPT] connect failed: %d (errno %d)\n", err, errno);
		goto clean_up;
	}

	/* Send HTTP GET */
	char req_hdr[256];
	snprintf(req_hdr, sizeof(req_hdr),
		 "GET %s HTTP/1.1\r\n"
		 "Host: %s\r\n"
		 "User-Agent: nRF9151-DK\r\n"
		 "Connection: close\r\n\r\n",
		 ODPT_PATH, ODPT_HOSTNAME);

	err = send(fd, req_hdr, strlen(req_hdr), 0);
	if (err < 0) {
		printk("[ODPT] send failed: %d\n", errno);
		goto clean_up;
	}

	printk("[ODPT] Request sent. Receiving response...\n");

	while (total_bytes < sizeof(recv_buf) - 1) {
		int received = recv(fd, &recv_buf[total_bytes], sizeof(recv_buf) - 1 - total_bytes, 0);
		if (received <= 0) {
			break;
		}
		total_bytes += received;
	}

	printk("[ODPT] Received %d bytes from server.\n", total_bytes);

	/* Find end of HTTP headers (\r\n\r\n) */
	if (total_bytes > 0) {
		recv_buf[total_bytes] = '\0';
		char *body = strstr(recv_buf, "\r\n\r\n");
		if (body) {
			body += 4;
			size_t body_len = total_bytes - (body - recv_buf);
			printk("[ODPT] Protobuf body length: %d bytes\n", body_len);
			parse_gtfs_protobuf((const uint8_t *)body, body_len, cur_lat, cur_lon, station_name, out_info);
		}
	}

clean_up:
	if (res) freeaddrinfo(res);
	if (fd >= 0) close(fd);
	return (out_info->success ? 0 : -1);
}
