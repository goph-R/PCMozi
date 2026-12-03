/* Subtitle text: DejaVu Sans Bold, white with a black outline, as large as
 * the picture asks for. */
#ifndef SUBFONT_H
#define SUBFONT_H

#include <stdint.h>

/* Draws UTF-8 text (lines separated by '\n', long lines are wrapped),
 * centred, with its last line ending at bottom_y. */
void subfont_draw(uint32_t *fb, int fb_w, int fb_h, const char *text, int bottom_y);

#endif
