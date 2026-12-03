#include <stdlib.h>
#include <string.h>

#include "font.h"
#include "subfont.h"
#include "ui.h"

#define MAX_LINES   5
#define MAX_GLYPHS  512

/* The letters are 34 pixels high on a 720-line picture and grow with it. */
static int size_for(int W, int H)
{
    int px = 34 * ui_picture_ref(W, H) / 720;
    return px < 12 ? 12 : px;
}

static int radius_for(int px) { return px >= 44 ? 3 + (px - 44) / 24 : px >= 24 ? 2 : 1; }

/* The outline is the glyph grown by `radius` pixels in every direction. */
static void make_outline(FontGlyph *g, int r)
{
    int ow = g->w + 2 * r, oh = g->h + 2 * r;

    g->outline = calloc((size_t)ow * oh, 1);
    if (!g->outline)
        return;
    for (int y = 0; y < g->h; y++) {
        for (int x = 0; x < g->w; x++) {
            uint8_t a = g->cov[y * g->w + x];
            if (!a)
                continue;
            for (int dy = -r; dy <= r; dy++) {
                for (int dx = -r; dx <= r; dx++) {
                    if (dx * dx + dy * dy > r * r + r)      /* roughly a disc */
                        continue;
                    uint8_t *o = &g->outline[(y + r + dy) * ow + (x + r + dx)];
                    if (*o < a)
                        *o = a;
                }
            }
        }
    }
}

/* Blends one coverage plane in a single colour (0 = black, 255 = white). */
static void blend(uint32_t *fb, int W, int H, int x0, int y0, const uint8_t *cov, int w, int h, unsigned level)
{
    for (int y = 0; y < h; y++) {
        int py = y0 + y;
        if (py < 0 || py >= H)
            continue;
        for (int x = 0; x < w; x++) {
            int px = x0 + x;
            unsigned a = cov[y * w + x];
            if (!a || px < 0 || px >= W)
                continue;
            uint32_t *d = &fb[(size_t)py * W + px];
            unsigned r = (*d >> 16) & 255, g = (*d >> 8) & 255, b = *d & 255;
            r += ((int)level - (int)r) * (int)a / 255;
            g += ((int)level - (int)g) * (int)a / 255;
            b += ((int)level - (int)b) * (int)a / 255;
            *d = 0xFF000000u | r << 16 | g << 8 | b;
        }
    }
}

static int width_of(int px, const int *cps, int n)
{
    int w = 0;

    for (int i = 0; i < n; i++) {
        FontGlyph *g = font_glyph(FONT_SUB, px, cps[i]);
        if (g)
            w += g->advance;
    }
    return w;
}

static void draw_line(uint32_t *fb, int W, int H, int px, const int *cps, int n, int top_y)
{
    int x0 = (W - width_of(px, cps, n)) / 2, r = radius_for(px);
    int base = top_y + font_ascent(FONT_SUB, px);

    for (int pass = 0; pass < 2; pass++) {          /* all outlines first, then the letters */
        int x = x0;
        for (int i = 0; i < n; i++) {
            FontGlyph *g = font_glyph(FONT_SUB, px, cps[i]);
            if (!g)
                continue;
            if (g->cov) {
                if (pass == 0) {
                    if (!g->outline)
                        make_outline(g, r);
                    if (g->outline)
                        blend(fb, W, H, x + g->xoff - r, base + g->yoff - r, g->outline,
                              g->w + 2 * r, g->h + 2 * r, 0);
                } else {
                    blend(fb, W, H, x + g->xoff, base + g->yoff, g->cov, g->w, g->h, 255);
                }
            }
            x += g->advance;
        }
    }
}

void subfont_draw(uint32_t *fb, int fb_w, int fb_h, const char *text, int bottom_y)
{
    static int cps[MAX_GLYPHS];
    int start[MAX_LINES], len[MAX_LINES], lines = 0, n = 0;

    int px = size_for(fb_w, fb_h), line_h = font_line_height(FONT_SUB, px);
    if (!text[0])
        return;

    /* Split into lines: at '\n', and at the last space that still fits. */
    int max_w = fb_w * 9 / 10;
    int line_start = 0, last_space = -1;
    while (lines < MAX_LINES) {
        int cp = *text ? font_next_cp(&text) : 0;
        if (cp == 0 || cp == '\n' || n >= MAX_GLYPHS - 1) {
            start[lines] = line_start;
            len[lines++] = n - line_start;
            line_start = n;
            last_space = -1;
            if (cp != '\n')
                break;
            continue;
        }
        if (cp == '\r')
            continue;
        if (cp == ' ')
            last_space = n;
        cps[n++] = cp;
        if (width_of(px, cps + line_start, n - line_start) > max_w && last_space > line_start) {
            start[lines] = line_start;
            len[lines++] = last_space - line_start;
            line_start = last_space + 1;
            last_space = -1;
        }
    }

    int y = bottom_y - lines * line_h;
    for (int i = 0; i < lines; i++, y += line_h)
        if (len[i] > 0)
            draw_line(fb, fb_w, fb_h, px, cps + start[i], len[i], y);
}
