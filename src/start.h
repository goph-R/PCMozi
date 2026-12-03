/* The picture the program shows when it has no video to play. */
#ifndef START_H
#define START_H

#include <stdint.h>

/* Draws assets/start.png (linked into the program) whole and centred on
 * black: in its own size times the system's size setting (see plat_scale)
 * if that fits, smaller if it does not. */
void start_draw(uint32_t *fb, int fb_w, int fb_h);

#endif
