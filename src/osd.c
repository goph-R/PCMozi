#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "font_data.h"
#include "osd.h"
#include "plat.h"

#define LOG_LINES 64
#define LOG_COLS  160

static char            g_lines[LOG_LINES][LOG_COLS];
static int             g_count;                 /* total lines ever logged */
static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static FILE           *g_file;                  /* optional copy of the log on disk */

void osd_log_to_file(const char *path)
{
    pthread_mutex_lock(&g_lock);
    if (g_file)
        fclose(g_file);
    g_file = plat_fopen(path, "w");
    pthread_mutex_unlock(&g_lock);
}

void osd_log(const char *fmt, ...)
{
    char line[LOG_COLS];
    va_list ap;

    va_start(ap, fmt);
    vsnprintf(line, sizeof(line), fmt, ap);
    va_end(ap);

    printf("[mozi] %s\n", line);

    pthread_mutex_lock(&g_lock);
    memcpy(g_lines[g_count % LOG_LINES], line, LOG_COLS);
    g_count++;
    if (g_file) {                               /* flushed per line: must survive a freeze */
        fprintf(g_file, "%8.3f  %s\n", (double)plat_time_us() / 1e6, line);
        fflush(g_file);
    }
    pthread_mutex_unlock(&g_lock);
}

/* Reads one UTF-8 character and returns the closest printable ASCII one:
 * accented Latin letters lose their accent, anything else becomes '?'.
 * (The built-in font only has ASCII.) */
static unsigned next_char(const char **text)
{
    static const char latin1[] =            /* U+00C0 .. U+00FF */
        "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTsaaaaaaaceeeeiiiidnooooo/ouuuuyty";
    const unsigned char *p = (const unsigned char *)*text;
    unsigned c = *p++, cp = c;
    int extra = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;

    if (extra)
        cp = c & (0x3F >> extra);
    for (; extra > 0 && (*p & 0xC0) == 0x80; extra--)
        cp = (cp << 6) | (*p++ & 0x3F);
    *text = (const char *)p;

    if (cp >= 32 && cp <= 126) return cp;
    if (cp >= 0xC0 && cp <= 0xFF) return (unsigned char)latin1[cp - 0xC0];
    switch (cp) {
    case 0x150: return 'O';  case 0x151: return 'o';    /* O, o with double acute */
    case 0x170: return 'U';  case 0x171: return 'u';    /* U, u with double acute */
    case 0x2013: case 0x2014: return '-';
    case 0x2018: case 0x2019: return '\'';
    case 0x201C: case 0x201D: return '"';
    }
    return '?';
}

/* The font has one size; where the system asks for larger texts, every
 * dot of it is drawn as a square of dots. */
static int zoom(int fb_h)
{
    int k = (int)(plat_scale() + 0.5);
    (void)fb_h;
    return k < 1 ? 1 : k > 4 ? 4 : k;
}

int osd_text(uint32_t *fb, int fb_w, int fb_h, int x, int y,
             const char *text, uint32_t fg, uint32_t bg)
{
    int k = zoom(fb_h);

    while (*text) {
        unsigned c = next_char(&text);
        if (x >= 0 && y >= 0 && x + FONT_W * k <= fb_w && y + FONT_H * k <= fb_h) {
            const unsigned short *glyph = font_rows[c - 32];
            for (int row = 0; row < FONT_H * k; row++) {
                uint32_t *dst = fb + (size_t)(y + row) * fb_w + x;
                unsigned bits = glyph[row / k];
                for (int col = 0; col < FONT_W * k; col++) {
                    if (bits & (0x8000u >> col / k))
                        dst[col] = fg;
                    else if (bg >> 24)              /* bg 0 = leave what is there */
                        dst[col] = bg;
                }
            }
        }
        x += FONT_W * k;
    }
    return x;
}

void osd_fill(uint32_t *fb, int fb_w, int fb_h, int x, int y, int w, int h, uint32_t colour)
{
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > fb_w) w = fb_w - x;
    if (y + h > fb_h) h = fb_h - y;
    for (int row = 0; row < h; row++) {
        uint32_t *dst = fb + (size_t)(y + row) * fb_w + x;
        for (int col = 0; col < w; col++)
            dst[col] = colour;
    }
}

int osd_font_width(int fb_h)  { return FONT_W * zoom(fb_h); }
int osd_font_height(int fb_h) { return FONT_H * zoom(fb_h); }

void osd_last_line(char *out, int out_size)
{
    pthread_mutex_lock(&g_lock);
    snprintf(out, (size_t)out_size, "%s", g_count ? g_lines[(g_count - 1) % LOG_LINES] : "");
    pthread_mutex_unlock(&g_lock);
}

void osd_show_log(void)
{
    uint32_t *fb = plat_backbuffer();
    int w = plat_width(), h = plat_height();
    const uint32_t bg = 0xFF101428u, fg = 0xFFE8E8F0u;
    const int margin = h / 18, fw = osd_font_width(h), fh = osd_font_height(h);
    int rows = (h - 2 * margin) / fh;
    int cols = (w - 2 * margin) / fw;

    if (rows < 1) rows = 1;
    if (cols < 1) cols = 1;

    for (size_t i = 0; i < (size_t)w * h; i++)
        fb[i] = bg;

    if (rows > LOG_LINES) rows = LOG_LINES;
    if (cols > LOG_COLS - 1) cols = LOG_COLS - 1;

    pthread_mutex_lock(&g_lock);
    int first = g_count > rows ? g_count - rows : 0;
    for (int i = first; i < g_count; i++) {
        char line[LOG_COLS];
        memcpy(line, g_lines[i % LOG_LINES], LOG_COLS);
        line[cols] = '\0';
        osd_text(fb, w, h, margin, margin + (i - first) * fh, line, fg, bg);
    }
    pthread_mutex_unlock(&g_lock);

    plat_flip();
}
