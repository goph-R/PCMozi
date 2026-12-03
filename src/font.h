/* Letters from the font files that are linked into the program, at any
 * pixel size. Sizes that were used stay ready. Main thread only. */
#ifndef FONT_H
#define FONT_H

#include <stdint.h>

enum { FONT_UI, FONT_SUB };     /* Noto Sans; DejaVu Sans Bold */

typedef struct {
    int      cp;
    uint8_t *cov;               /* w*h coverage, NULL for an empty glyph */
    int      w, h;
    int      xoff, yoff;        /* top left corner, from the pen position on the baseline */
    int      advance;
    uint8_t *outline;           /* for the caller to fill; freed with the glyph */
} FontGlyph;

/* The glyph of a character; one it does not have becomes '?'. The pointer is
 * good until another pixel size of the same face is asked for. NULL only if
 * the font itself cannot be used. */
FontGlyph *font_glyph(int face, int px, int cp);

/* Height above the baseline, and the distance from one line to the next. */
int        font_ascent(int face, int px);
int        font_line_height(int face, int px);

/* Reads one UTF-8 character and moves *text past it. */
int        font_next_cp(const char **text);

#endif
