/*
 * nRF9151-DK Smart Transit Device for Open-EP PIXPAPER-213-C (2.13" 4-Color EPD, 250x122)
 *
 * Non-conflicting wiring (defined in boards/nrf9151dk_nrf9151_ns.overlay):
 *   3.3V -> VDD (3.3V ONLY, Board Configurator VDD_GPIO = 3.3V)
 *   GND  -> GND
 *   MOSI -> D11 (P0.11)
 *   SCK  -> D13 (P0.13)
 *   CS#  -> D10 (P0.10)
 *   DC#  -> D2  (P0.02)  [No conflict with LED4 (P0.05)!]
 *   RST# -> D6  (P0.06)
 *   BUSY -> D7  (P0.07)  [Idle=HIGH, Busy=LOW]
 */

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/gpio.h>
#include <modem/nrf_modem_lib.h>
#include <modem/lte_lc.h>
#include <stdio.h>
#include <string.h>

#include "epaper_213c.h"
#include "station_finder.h"
#include "station_timetable.h"
#include "time_service.h"
#include "gnss_service.h"
#include "odpt_service.h"

#include <dk_buttons_and_leds.h>

#define SW_MODE_NONE        0
#define SW_MODE_RECENT      1  /* Button 1 (SW1): 最寄り駅 直近発車カード (4色) */
#define SW_MODE_FULLDAY     2  /* Button 2 (SW2): 最寄り駅 6時間時刻表 (押すたびページ送り) */
#define SW_MODE_SRT_RECENT  3  /* Button 3 (SW3): 最寄りSRT停留所 直近発車カード (赤ヘッダー) */
#define SW_MODE_SRT_MAP     4  /* Button 4 (SW4): 4色ベクターSRT路線図 ＆ ライブバス位置 */
#define SW_MODE_SRT_STATUS  5  /* SW3 + SW4 同時: 最寄りSRT 運行情報・遅延モニタ */

static int last_rendered_mode = SW_MODE_NONE;
static int timetable_page_idx = 0;

static void update_leds_standby(void)
{
	if (gnss_service_has_fix()) {
		/* All 4 LEDs are free (DC moved to D2 / P0.02) */
		dk_set_leds(DK_LED1_MSK | DK_LED2_MSK | DK_LED3_MSK | DK_LED4_MSK);
	} else {
		dk_set_leds(DK_NO_LEDS_MSK);
	}
}

static void button_handler(uint32_t button_state, uint32_t has_changed)
{
	ARG_UNUSED(button_state);
	ARG_UNUSED(has_changed);
	/* Handled in main loop via direct polling with chord & long-press detection */
}

static void handle_transit_request(int mode)
{
	int err;

	/* 1. 時刻取得 (GNSS原子時計 / LTE-M NITZ / 内蔵RTCフォールバック) */
	nitz_time_t cur_time;
	time_service_get_time(&cur_time);
	printk("\n>>> Current Time: %02d:%02d:%02d (Synced=%d) <<<\n",
	       cur_time.hour, cur_time.min, cur_time.sec, cur_time.is_synced);

	/* 2. 現在地取得 (未Fix時は名古屋駅の基準座標へフォールバック) */
	double cur_lat = 35.170915;
	double cur_lon = 136.881537;
	bool has_fix = false;
	gnss_service_get_location(&cur_lat, &cur_lon, &has_fix);
	printk("[TRANSIT] Location: %.6f N, %.6f E (GNSS Fix=%d)\n", cur_lat, cur_lon, has_fix);

	/* 3. PIXPAPER-213-C は更新後パーク状態になるため毎回 HWリセット＋再初期化 */
	err = epd_init();
	if (err) {
		printk("[EPD-213C] epd_init failed: %d\n", err);
		return;
	}

	station_t nearest_station;
	double distance_m = 0.0;

	/* LED4 ON while panel is actively refreshing (~15-25 s) */
	dk_set_led_on(DK_LED4);

	if (mode == SW_MODE_RECENT || mode == SW_MODE_FULLDAY) {
		err = station_find_nearest(cur_lat, cur_lon, &nearest_station, &distance_m);
		if (err == 0) {
			printk(">>> NEAREST RAIL/SUBWAY: %s (%s), Dist: %.1f m <<<\n",
			       nearest_station.name, nearest_station.line, distance_m);
		}

		if (mode == SW_MODE_RECENT) {
			timetable_page_idx = 0;
			draw_rail_direct_screen(cur_lat, cur_lon, &nearest_station, distance_m,
						cur_time.hour, cur_time.min);
		} else {
			if (last_rendered_mode == SW_MODE_FULLDAY) {
				timetable_page_idx = (timetable_page_idx + 1) % 4;
			} else {
				timetable_page_idx = 0;
			}
			draw_full_day_timetable_screen(cur_lat, cur_lon, &nearest_station, distance_m,
						       cur_time.hour, cur_time.min, timetable_page_idx);
		}
	} else if (mode == SW_MODE_SRT_RECENT || mode == SW_MODE_SRT_STATUS || mode == SW_MODE_SRT_MAP) {
		timetable_page_idx = 0;
		err = station_find_nearest_srt(cur_lat, cur_lon, &nearest_station, &distance_m);
		if (err == 0) {
			printk(">>> NEAREST SRT STOP: %s (%s), Dist: %.1f m <<<\n",
			       nearest_station.name, nearest_station.line, distance_m);
		}

		if (mode == SW_MODE_SRT_RECENT) {
			draw_srt_timetable_screen(cur_lat, cur_lon, &nearest_station, distance_m,
						  cur_time.hour, cur_time.min);
		} else if (mode == SW_MODE_SRT_STATUS) {
			draw_srt_status_screen(cur_lat, cur_lon, &nearest_station, distance_m,
					       "正常運行中", 0, cur_time.hour, cur_time.min);
		} else if (mode == SW_MODE_SRT_MAP) {
			odpt_srt_live_info_t live_info = {0};
			int odpt_err = odpt_service_fetch_vehicle_positions(cur_lat, cur_lon,
									    nearest_station.name,
									    &live_info);
			if (odpt_err != 0) {
				printk("[MAP] ODPT live fetch offline/empty; using timetable fallback.\n");
			}
			draw_srt_vector_map_screen(cur_lat, cur_lon, &nearest_station, distance_m,
						   &live_info, cur_time.hour, cur_time.min);
		}
	}

	/* 4. パネルをパーク状態へ移行 */
	epd_sleep();
	last_rendered_mode = mode;
	printk(">>> Render complete! Returning to standby <<<\n");
}

int main(void)
{
	printk("\n======================================================\n");
	printk("  nRF9151-DK Smart Transit (PIXPAPER-213-C 4-Color)   \n");
	printk("======================================================\n");
	printk(">> Display: 250x122 4-Color (Black/White/Yellow/Red)\n");
	printk(">> Wiring : DC=D2(P0.02) RST=D6 BUSY=D7 CS=D10 MOSI=D11 SCK=D13\n");
	printk(">> Buttons: SW1:Rail  SW2:Table(Page)  SW3:SRT  SW4:VectorMap\n");
	printk(">>          SW3+SW4:SRT Status  |  SW1+SW2(1.2s):Nagoya Sim\n");
	printk("======================================================\n");

	/* 0. Modem Library */
	int m_err = nrf_modem_lib_init();
	if (m_err && m_err != -EALREADY) {
		printk("[MODEM] nrf_modem_lib_init error: %d\n", m_err);
	} else {
		printk("[MODEM] Modem library ready.\n");
	}

	/* 1. DK LEDs & Buttons (all 4 LEDs + 4 Buttons non-conflicting) */
	dk_leds_init();
	int err = dk_buttons_init(button_handler);
	if (err) {
		printk("[BUTTON] dk_buttons_init error: %d\n", err);
	}

	/* 2. E-Paper GPIOs (from DT overlay) */
	epd_gpio_setup();

	/* 3. Time Service (LTE-M NITZ) & ODPT Root CA */
	time_service_init();
	printk("\n[BOOT] Connecting to LTE-M for Japan Standard Time (NITZ)...\n");
	time_service_sync_nitz();
	odpt_service_init();

	/* 4. Start Background Hardware GNSS + A-GNSS */
	gnss_service_init_and_start();

	/* 5. Initial Screen Render (SW1: Rail Direct Card) */
	printk("\n[BOOT] Rendering Initial 4-Color Transit Screen...\n");
	dk_set_leds(DK_LED1_MSK);
	handle_transit_request(SW_MODE_RECENT);
	update_leds_standby();

	const struct device *gpio_dev = DEVICE_DT_GET(DT_NODELABEL(gpio0));
	int last_b1 = (gpio_pin_get_raw(gpio_dev, 8) == 0);
	int last_b2 = (gpio_pin_get_raw(gpio_dev, 9) == 0);
	int last_b3 = (gpio_pin_get_raw(gpio_dev, 18) == 0);
	int last_b4 = (gpio_pin_get_raw(gpio_dev, 19) == 0);

	bool fix_auto_drawn = false;
	printk("\n[STANDBY] Ready for button input (refresh takes ~15-25 s)...\n");

	while (1) {
		/* Auto-refresh once when GNSS acquires its first real satellite fix */
		if (gnss_service_has_fix() && !fix_auto_drawn) {
			fix_auto_drawn = true;
			printk("\n>>> [GNSS FIX] Updating 4-Color Display with live location... <<<\n");
			dk_set_leds(DK_LED1_MSK | DK_LED2_MSK);
			handle_transit_request(SW_MODE_RECENT);
			update_leds_standby();
			last_b1 = (gpio_pin_get_raw(gpio_dev, 8) == 0);
			last_b2 = (gpio_pin_get_raw(gpio_dev, 9) == 0);
			last_b3 = (gpio_pin_get_raw(gpio_dev, 18) == 0);
			last_b4 = (gpio_pin_get_raw(gpio_dev, 19) == 0);
			continue;
		}

		int b1 = (gpio_pin_get_raw(gpio_dev, 8) == 0);
		int b2 = (gpio_pin_get_raw(gpio_dev, 9) == 0);
		int b3 = (gpio_pin_get_raw(gpio_dev, 18) == 0);
		int b4 = (gpio_pin_get_raw(gpio_dev, 19) == 0);

		if ((b3 && !last_b3) || (b4 && !last_b4)) {
			k_msleep(80);
			int b3_chk = (gpio_pin_get_raw(gpio_dev, 18) == 0);
			int b4_chk = (gpio_pin_get_raw(gpio_dev, 19) == 0);

			if (b3_chk && b4_chk) {
				printk("\n>>> [SW3 + SW4] SRT Live Status Monitor <<<\n");
				dk_set_leds(DK_LED2_MSK | DK_LED3_MSK);
				handle_transit_request(SW_MODE_SRT_STATUS);
				update_leds_standby();
			} else if (b3_chk) {
				printk("\n>>> [SW3] Nearest SRT Bus Timetable Card <<<\n");
				dk_set_leds(DK_LED3_MSK);
				handle_transit_request(SW_MODE_SRT_RECENT);
				update_leds_standby();
			} else if (b4_chk) {
				printk("\n>>> [SW4] 4-Color Vector SRT Route Map <<<\n");
				dk_set_leds(DK_LED3_MSK);
				handle_transit_request(SW_MODE_SRT_MAP);
				update_leds_standby();
			}

			last_b1 = (gpio_pin_get_raw(gpio_dev, 8) == 0);
			last_b2 = (gpio_pin_get_raw(gpio_dev, 9) == 0);
			last_b3 = (gpio_pin_get_raw(gpio_dev, 18) == 0);
			last_b4 = (gpio_pin_get_raw(gpio_dev, 19) == 0);
			continue;
		} else if ((b1 && !last_b1) || (b2 && !last_b2)) {
			k_msleep(80);
			int b1_chk = (gpio_pin_get_raw(gpio_dev, 8) == 0);
			int b2_chk = (gpio_pin_get_raw(gpio_dev, 9) == 0);

			if (b1_chk && b2_chk) {
				int hold_ms = 80;
				bool long_pressed = false;
				while ((gpio_pin_get_raw(gpio_dev, 8) == 0) &&
				       (gpio_pin_get_raw(gpio_dev, 9) == 0)) {
					k_msleep(50);
					hold_ms += 50;
					if (hold_ms >= 1200) {
						long_pressed = true;
						break;
					}
				}
				if (long_pressed) {
					printk("\n>>> [SW1+SW2 LONG-PRESS] Nagoya Station Simulation Mode! <<<\n");
					fix_auto_drawn = true;
					gnss_service_simulate_fix(35.170915, 136.881537);
					dk_set_leds(DK_LED1_MSK | DK_LED2_MSK);
					handle_transit_request(SW_MODE_RECENT);
					update_leds_standby();
					while ((gpio_pin_get_raw(gpio_dev, 8) == 0) ||
					       (gpio_pin_get_raw(gpio_dev, 9) == 0)) {
						k_msleep(50);
					}
				}
			} else if (b1_chk) {
				printk("\n>>> [SW1] Rail Direct Timetable Card <<<\n");
				dk_set_leds(DK_LED1_MSK);
				handle_transit_request(SW_MODE_RECENT);
				update_leds_standby();
			} else if (b2_chk) {
				printk("\n>>> [SW2] 6-Hour Focused Timetable <<<\n");
				dk_set_leds(DK_LED2_MSK);
				handle_transit_request(SW_MODE_FULLDAY);
				update_leds_standby();
			}

			last_b1 = (gpio_pin_get_raw(gpio_dev, 8) == 0);
			last_b2 = (gpio_pin_get_raw(gpio_dev, 9) == 0);
			last_b3 = (gpio_pin_get_raw(gpio_dev, 18) == 0);
			last_b4 = (gpio_pin_get_raw(gpio_dev, 19) == 0);
			continue;
		}

		last_b1 = b1;
		last_b2 = b2;
		last_b3 = b3;
		last_b4 = b4;
		k_msleep(25);
	}

	return 0;
}
