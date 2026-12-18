#ifndef EPAPER_213C_H_
#define EPAPER_213C_H_

#include <zephyr/kernel.h>
#include <zephyr/drivers/gpio.h>
#include <stdbool.h>
#include <stdint.h>

/* Physical panel dimensions (landscape) */
#define EPD_WIDTH        250
#define EPD_HEIGHT       122

/* Controller RAM dimensions: 128 rows (32 bytes @ 2bpp) x 250 columns = 8,000 bytes */
#define EPD_COL_STRIDE   32
#define EPD_BUFFER_SIZE  (EPD_WIDTH * EPD_COL_STRIDE)

/* 2-bit native color codes for Open-EP PIXPAPER-213-C */
#define EPD_BLACK        0x00U  /* 0b00 */
#define EPD_WHITE        0x01U  /* 0b01 */
#define EPD_YELLOW       0x02U  /* 0b10 */
#define EPD_RED          0x03U  /* 0b11 */

/* Configure GPIOs from zephyr,user DT overlay (does not disturb screen) */
int epd_gpio_setup(void);

/* Hardware reset + official PIXPAPER-213-C initialization sequence */
int epd_init(void);

/* Fill 2bpp framebuffer with one of the 4 native colors */
void epd_clear_buffer(uint8_t color);

/* Stream framebuffer to panel and run full 4-color refresh (~15-25 s) */
int epd_display_frame(void);

/* Park panel after refresh (RST=LOW, DC=LOW, SPI idle) */
void epd_sleep(void);

/* 4-color drawing primitives */
void epd_draw_pixel(int x, int y, uint8_t color);
void epd_draw_line(int x0, int y0, int x1, int y1, uint8_t color);
void epd_draw_thick_line(int x0, int y0, int x1, int y1, int thickness, uint8_t color);
void epd_draw_rect(int x, int y, int w, int h, uint8_t color, bool fill);
void epd_draw_circle(int cx, int cy, int r, uint8_t color, bool fill);

/* Typography (8x16 ASCII, 5x7 mini ASCII, 16x16 Japanese UTF-8) */
void epd_draw_char(int x, int y, char c, uint8_t color, int scale);
void epd_draw_char_mini(int x, int y, char c, uint8_t color);
void epd_draw_string_mini(int x, int y, const char *str, uint8_t color);
void epd_draw_string_jp(int x, int y, const char *str, uint8_t color, int scale);
void epd_draw_string_jp_max_x(int x, int y, int max_x, const char *str, uint8_t color, int scale);
void epd_draw_string(int x, int y, const char *str, uint8_t color, int scale);

/* Optional: load a 7,750-byte Open-EP packed 4-color image */
void epd_draw_packed_image(const uint8_t *packed_7750);

#endif /* EPAPER_213C_H_ */
