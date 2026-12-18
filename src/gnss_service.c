#include "gnss_service.h"
#include "time_service.h"
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <nrf_modem_gnss.h>
#include <modem/nrf_modem_lib.h>
#include <modem/lte_lc.h>
#include <dk_buttons_and_leds.h>
#include <stdio.h>

LOG_MODULE_REGISTER(gnss_service, LOG_LEVEL_INF);

/* タイムアウト時間: 5分 (300秒) */
#define GNSS_TIMEOUT_SECONDS 300

/* Fallback coordinates when GNSS has not yet acquired a fix (Nagoya Station) */
#define DEFAULT_LATITUDE  35.170915
#define DEFAULT_LONGITUDE 136.881537

static gnss_location_t current_location = {
	.latitude = DEFAULT_LATITUDE,
	.longitude = DEFAULT_LONGITUDE,
	.has_fix = false,
	.satellites_tracked = 0,
	.satellites_used = 0,
	.ttff_seconds = 0
};

static volatile bool gnss_done = false;
static struct nrf_modem_gnss_pvt_data_frame last_pvt;
static int64_t start_time_ms = 0;
static K_SEM_DEFINE(gnss_start_sem, 0, 1);

static void gnss_event_handler(int event)
{
	int retval;

	switch (event) {
	case NRF_MODEM_GNSS_EVT_PVT:
		retval = nrf_modem_gnss_read(&last_pvt, sizeof(last_pvt), NRF_MODEM_GNSS_DATA_PVT);
		if (retval == 0) {
			int tracked = 0;
			int in_fix = 0;
			for (int i = 0; i < NRF_MODEM_GNSS_MAX_SATELLITES; ++i) {
				if (last_pvt.sv[i].sv > 0) {
					tracked++;
					if (last_pvt.sv[i].flags & NRF_MODEM_GNSS_SV_FLAG_USED_IN_FIX) {
						in_fix++;
					}
				}
			}
			current_location.satellites_tracked = tracked;
			current_location.satellites_used = in_fix;

			if (last_pvt.flags & NRF_MODEM_GNSS_PVT_FLAG_FIX_VALID) {
				current_location.latitude = last_pvt.latitude;
				current_location.longitude = last_pvt.longitude;
				current_location.has_fix = true;
				current_location.ttff_seconds = (uint32_t)((k_uptime_get() - start_time_ms) / 1000);

				/* Synchronize Atomic Clock from GNSS UTC Time */
				if (last_pvt.datetime.year > 2020) {
					time_service_set_gnss_time(last_pvt.datetime.year,
								   last_pvt.datetime.month,
								   last_pvt.datetime.day,
								   last_pvt.datetime.hour,
								   last_pvt.datetime.minute,
								   last_pvt.datetime.seconds);
				}

				/* GNSS Fix acquired: turn ON all 4 LEDs (DC moved to D2, P0.05 is free) */
				dk_set_leds(DK_LED1_MSK | DK_LED2_MSK | DK_LED3_MSK | DK_LED4_MSK);

				printk("\n======================================================\n");
				printk(">>> [GNSS FIX ACQUIRED!] -> LED 1..4 Turned ON <<<\n");
				printk(">>> Latitude : %f N\n", current_location.latitude);
				printk(">>> Longitude: %f E\n", current_location.longitude);
				printk(">>> TTFF     : %u seconds (SVs tracked: %d, used: %d)\n",
				       current_location.ttff_seconds, tracked, in_fix);
				printk("======================================================\n\n");

				/* 測位成功のため、GNSS受信を停止して省電力化 */
				nrf_modem_gnss_stop();
				lte_lc_func_mode_set(LTE_LC_FUNC_MODE_NORMAL);
				gnss_done = true;
			}
		}
		break;

	case NRF_MODEM_GNSS_EVT_FIX:
		/* PVTイベントで処理 */
		break;

	case NRF_MODEM_GNSS_EVT_BLOCKED:
		printk("[GNSS] Operation blocked by LTE\n");
		break;

	case NRF_MODEM_GNSS_EVT_UNBLOCKED:
		printk("[GNSS] Operation unblocked\n");
		break;

	default:
		break;
	}
}

static void gnss_thread_fn(void *p1, void *p2, void *p3)
{
	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	/* Wait until main() completes modem & NITZ initialization */
	k_sem_take(&gnss_start_sem, K_FOREVER);

	printk("\n======================================================\n");
	printk("  [GNSS THREAD] Starting Hardware GNSS Positioning     \n");
	printk("  [GNSS THREAD] Timeout: %d seconds (5 minutes)        \n", GNSS_TIMEOUT_SECONDS);
	printk("======================================================\n");

	/* GNSSファンクショナルモードをアクティベート */
	int err = lte_lc_func_mode_set(LTE_LC_FUNC_MODE_ACTIVATE_GNSS);
	if (err) {
		printk("[GNSS] lte_lc_func_mode_set(ACTIVATE_GNSS) returned: %d\n", err);
	}

	/* イベントハンドラを登録 */
	if (nrf_modem_gnss_event_handler_set(gnss_event_handler) != 0) {
		printk("[GNSS] Failed to set GNSS event handler\n");
		gnss_done = true;
		return;
	}

	/* QZSS (みちびき) の受信を有効化 */
	nrf_modem_gnss_qzss_nmea_mode_set(NRF_MODEM_GNSS_QZSS_NMEA_MODE_CUSTOM);

	/* 動作モード設定: 連続測位 (1秒間隔) */
	uint8_t use_case = NRF_MODEM_GNSS_USE_CASE_MULTIPLE_HOT_START;
	nrf_modem_gnss_use_case_set(use_case);
	nrf_modem_gnss_fix_retry_set(0);
	nrf_modem_gnss_fix_interval_set(1);

	/* GNSS受信開始 */
	start_time_ms = k_uptime_get();
	if (nrf_modem_gnss_start() != 0) {
		printk("[GNSS] Failed to start GNSS receiver\n");
		gnss_done = true;
		return;
	}

	printk("[GNSS] Receiver active. Searching for satellites (GPS + QZSS)...\n");

	/* 3分間 (180秒) のカウントダウン監視ループ */
	int elapsed_sec = 0;
	while (!current_location.has_fix && elapsed_sec < GNSS_TIMEOUT_SECONDS) {
		k_sleep(K_SECONDS(1));
		elapsed_sec++;

		/* 10秒おきに進捗をコンソールへ通知 */
		if (elapsed_sec % 10 == 0) {
			printk("[GNSS Search] %d/%d sec elapsed | Satellites Tracked: %d, Used: %d\n",
			       elapsed_sec, GNSS_TIMEOUT_SECONDS,
			       current_location.satellites_tracked,
			       current_location.satellites_used);
		}
	}

	if (!current_location.has_fix) {
		printk("\n======================================================\n");
		printk(">>> [GNSS TIMEOUT] Reached 5 minutes (300s) limit! <<<\n");
		printk(">>> Falling back to Preset Coordinates:               <<<\n");
		printk(">>> Latitude : %f N (Preset Nagoya)             <<<\n", current_location.latitude);
		printk(">>> Longitude: %f E (Preset Nagoya)             <<<\n", current_location.longitude);
		printk("======================================================\n\n");

		/* タイムアウトしたためGNSSモデムを停止して電力を節約 */
		nrf_modem_gnss_stop();
		lte_lc_func_mode_set(LTE_LC_FUNC_MODE_NORMAL);
	}

	gnss_done = true;
}

K_THREAD_DEFINE(gnss_thread_id, 4096, gnss_thread_fn, NULL, NULL, NULL, 6, 0, 0);

int gnss_service_init_and_start(void)
{
	k_sem_give(&gnss_start_sem);
	return 0;
}

void gnss_service_get_location(double *out_lat, double *out_lon, bool *out_has_fix)
{
	if (out_lat) *out_lat = current_location.latitude;
	if (out_lon) *out_lon = current_location.longitude;
	if (out_has_fix) *out_has_fix = current_location.has_fix;
}

void gnss_service_simulate_fix(double lat, double lon)
{
	current_location.latitude = lat;
	current_location.longitude = lon;
	current_location.has_fix = true;
	current_location.satellites_tracked = 8;
	current_location.satellites_used = 6;
	dk_set_leds(DK_LED1_MSK | DK_LED2_MSK | DK_LED3_MSK | DK_LED4_MSK);
	printk("\n======================================================\n");
	printk(">>> [SIMULATED GNSS FIX] Forced Location Fix Triggered! <<<\n");
	printk(">>> Latitude : %f N (Nagoya Station)\n", current_location.latitude);
	printk(">>> Longitude: %f E (Nagoya Station)\n", current_location.longitude);
	printk(">>> GNSS Fix Flag SET to TRUE! LED1..4 Turned ON!   <<<\n");
	printk("======================================================\n\n");
}

bool gnss_service_has_fix(void)
{
	return current_location.has_fix;
}

bool gnss_service_is_done(void)
{
	return gnss_done;
}
