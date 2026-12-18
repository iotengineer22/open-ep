/*
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef FONT_JAPANESE_H_
#define FONT_JAPANESE_H_

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

typedef struct {
	uint16_t unicode;
	uint8_t bitmap[32]; /* 16 rows x 2 bytes (16x16) */
} glyph_16x16_t;

/* Find 16x16 glyph bitmap for a Unicode codepoint (returns NULL if not found) */
const uint8_t *font_find_glyph_16x16(uint16_t unicode);

#endif /* FONT_JAPANESE_H_ */
