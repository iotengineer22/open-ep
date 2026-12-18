#ifndef GNSS_SERVICE_H_
#define GNSS_SERVICE_H_

#include <stdbool.h>
#include <stdint.h>

/* GNSS測位結果の保持構造体 */
typedef struct {
	double latitude;
	double longitude;
	bool has_fix;
	int satellites_tracked;
	int satellites_used;
	uint32_t ttff_seconds;
} gnss_location_t;

/* 初期化および電源ON時の3分間タイムアウトGNSS測位開始 */
int gnss_service_init_and_start(void);

/* 現在の位置情報を取得（Fix時は実測値、未Fix/タイムアウト時はプリセット座標） */
void gnss_service_get_location(double *out_lat, double *out_lon, bool *out_has_fix);

/* 疑似測位モード: 指定座標でFix状態をエミュレート */
void gnss_service_simulate_fix(double lat, double lon);

/* GNSSの測位状態を確認 */
bool gnss_service_has_fix(void);

/* 測位処理が終了（Fixまたはタイムアウト）しているか */
bool gnss_service_is_done(void);

#endif /* GNSS_SERVICE_H_ */
