#include <stdlib.h>

#include "blob.h"
#include "plat.h"
#include "start.h"

#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_STATIC
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#include "stb_image.h"

BLOB(start_blob, START_FILE);

static uint8_t *g_px;           /* w*h, 4 bytes each: red, green, blue, alpha */
static int      g_w, g_h, g_tried;

void start_draw(uint32_t *fb, int W, int H)
{
    if (!g_tried) {
        int channels;
        g_tried = 1;
        g_px = stbi_load_from_memory(start_blob, (int)(start_blob_end - start_blob), &g_w, &g_h, &channels, 4);
    }
    for (size_t i = 0; i < (size_t)W * H; i++)
        fb[i] = 0xFF000000u;
    if (!g_px || g_w < 1 || g_h < 1)
        return;

    /* As large as it was drawn, times the system's size setting; smaller if the window is. */
    double scale = plat_scale();
    int dw = (int)(g_w * scale + 0.5), dh = (int)(g_h * scale + 0.5);
    if (dw > W) { dh = (int)((int64_t)dh * W / dw); dw = W; }
    if (dh > H) { dw = (int)((int64_t)dw * H / dh); dh = H; }
    if (dw < 1 || dh < 1)
        return;
    int x0 = (W - dw) / 2, y0 = (H - dh) / 2;

    for (int y = 0; y < dh; y++) {
        uint32_t *d = fb + (size_t)(y0 + y) * W + x0;
        if (dw == g_w && dh == g_h) {
            const uint8_t *s = g_px + (size_t)y * g_w * 4;
            for (int x = 0; x < dw; x++, s += 4)
                d[x] = 0xFF000000u | (uint32_t)s[0] << 16 | (uint32_t)s[1] << 8 | s[2];
            continue;
        }
        if (dw > g_w) {                             /* larger: every dot is mixed from the four around its place */
            double fy = (y + 0.5) * g_h / dh - 0.5;
            int ya = (int)fy, wy = (int)((fy - ya) * 256);
            if (fy < 0) { ya = 0; wy = 0; }
            int yb = ya + 1 < g_h ? ya + 1 : g_h - 1;
            for (int x = 0; x < dw; x++) {
                double fx = (x + 0.5) * g_w / dw - 0.5;
                int xa = (int)fx, wx = (int)((fx - xa) * 256);
                if (fx < 0) { xa = 0; wx = 0; }
                int xb = xa + 1 < g_w ? xa + 1 : g_w - 1;
                const uint8_t *p00 = g_px + ((size_t)ya * g_w + xa) * 4, *p01 = g_px + ((size_t)ya * g_w + xb) * 4;
                const uint8_t *p10 = g_px + ((size_t)yb * g_w + xa) * 4, *p11 = g_px + ((size_t)yb * g_w + xb) * 4;
                uint32_t out = 0xFF000000u;
                for (int c = 0; c < 3; c++) {
                    int up = p00[c] * (256 - wx) + p01[c] * wx, down = p10[c] * (256 - wx) + p11[c] * wx;
                    out |= (uint32_t)((up * (256 - wy) + down * wy) >> 16) << (16 - 8 * c);
                }
                d[x] = out;
            }
            continue;
        }
        /* Smaller: every dot is the average of the part of the picture it covers. */
        int sy0 = (int)((int64_t)y * g_h / dh), sy1 = (int)((int64_t)(y + 1) * g_h / dh);
        if (sy1 <= sy0) sy1 = sy0 + 1;
        for (int x = 0; x < dw; x++) {
            int sx0 = (int)((int64_t)x * g_w / dw), sx1 = (int)((int64_t)(x + 1) * g_w / dw);
            unsigned r = 0, g = 0, b = 0, n = 0;
            if (sx1 <= sx0) sx1 = sx0 + 1;
            for (int sy = sy0; sy < sy1; sy++) {
                const uint8_t *s = g_px + ((size_t)sy * g_w + sx0) * 4;
                for (int sx = sx0; sx < sx1; sx++, s += 4, n++) {
                    r += s[0];
                    g += s[1];
                    b += s[2];
                }
            }
            d[x] = 0xFF000000u | (r / n) << 16 | (g / n) << 8 | (b / n);
        }
    }
}
