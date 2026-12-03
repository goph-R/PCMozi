#include <stdlib.h>
#include <string.h>

#include "blob.h"
#include "font.h"

#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#include "stb_truetype.h"

BLOB(font_ui_blob, FONT_UI_FILE);
BLOB(font_sub_blob, FONT_SUB_FILE);

#define FACES       2
#define SIZES       6           /* pixel sizes kept ready per face */
#define MIN_PX      6
#define MAX_PX      400

typedef struct {
    int         px;             /* 0 = free */
    unsigned    used;           /* when it was last asked for */
    float       scale;
    int         ascent, line_h;
    FontGlyph **slots;          /* hash table by code point */
    int         cap, count;
} Size;

typedef struct {
    stbtt_fontinfo info;
    int            state;       /* 0 = not tried, 1 = usable, -1 = broken */
    Size           sizes[SIZES];
} Face;

static Face     g_faces[FACES];
static unsigned g_clock;

int font_next_cp(const char **text)
{
    const unsigned char *p = (const unsigned char *)*text;
    unsigned c = *p++, cp = c;
    int extra = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;

    if (extra)
        cp = c & (0x3F >> extra);
    for (; extra > 0 && (*p & 0xC0) == 0x80; extra--)
        cp = (cp << 6) | (*p++ & 0x3F);
    *text = (const char *)p;
    return (int)cp;
}

static void size_clear(Size *s)
{
    for (int i = 0; i < s->cap; i++) {
        if (s->slots[i]) {
            free(s->slots[i]->cov);
            free(s->slots[i]->outline);
            free(s->slots[i]);
        }
    }
    free(s->slots);
    memset(s, 0, sizeof(*s));
}

static Size *size_of(int face, int px)
{
    Face *f = &g_faces[face >= 0 && face < FACES ? face : 0];
    Size *s = NULL;

    if (f->state == 0) {
        const uint8_t *blob = f == &g_faces[FONT_SUB] ? font_sub_blob : font_ui_blob;
        f->state = stbtt_InitFont(&f->info, blob, stbtt_GetFontOffsetForIndex(blob, 0)) ? 1 : -1;
    }
    if (f->state < 0)
        return NULL;
    if (px < MIN_PX) px = MIN_PX;
    if (px > MAX_PX) px = MAX_PX;

    for (int i = 0; i < SIZES; i++) {
        if (f->sizes[i].px == px) {
            f->sizes[i].used = ++g_clock;
            return &f->sizes[i];
        }
    }
    for (int i = 0; i < SIZES; i++)             /* a free place, or the one unused the longest */
        if (!s || (s->px && (!f->sizes[i].px || f->sizes[i].used < s->used)))
            s = &f->sizes[i];
    size_clear(s);

    int ascent, descent, gap;
    stbtt_GetFontVMetrics(&f->info, &ascent, &descent, &gap);
    s->px = px;
    s->used = ++g_clock;
    s->scale = stbtt_ScaleForMappingEmToPixels(&f->info, (float)px);
    s->ascent = (int)(ascent * s->scale + 0.5f);
    s->line_h = (int)((ascent - descent) * s->scale + 0.5f);
    return s;
}

static FontGlyph **slot_of(Size *s, int cp)
{
    unsigned i = ((unsigned)cp * 2654435761u) & (unsigned)(s->cap - 1);

    while (s->slots[i] && s->slots[i]->cp != cp)
        i = (i + 1) & (unsigned)(s->cap - 1);
    return &s->slots[i];
}

static FontGlyph *make_glyph(Face *f, Size *s, int cp)
{
    int index = stbtt_FindGlyphIndex(&f->info, cp);
    FontGlyph *g;

    if (index == 0 && cp != '?')                /* not in the font */
        return NULL;
    g = calloc(1, sizeof(*g));
    if (!g)
        return NULL;

    int advance, bearing, x0, y0, x1, y1;
    stbtt_GetGlyphHMetrics(&f->info, index, &advance, &bearing);
    stbtt_GetGlyphBitmapBox(&f->info, index, s->scale, s->scale, &x0, &y0, &x1, &y1);
    g->cp = cp;
    g->advance = (int)(advance * s->scale + 0.5f);
    g->xoff = x0;
    g->yoff = y0;
    if (x1 > x0 && y1 > y0 && (g->cov = calloc((size_t)(x1 - x0) * (y1 - y0), 1)) != NULL) {
        g->w = x1 - x0;
        g->h = y1 - y0;
        stbtt_MakeGlyphBitmap(&f->info, g->cov, g->w, g->h, g->w, s->scale, s->scale, index);
    }
    return g;
}

FontGlyph *font_glyph(int face, int px, int cp)
{
    Size *s = size_of(face, px);
    Face *f = &g_faces[face >= 0 && face < FACES ? face : 0];

    if (!s)
        return NULL;
    if (s->count * 2 >= s->cap) {               /* grow, and put everything in its new place */
        Size old = *s;
        s->cap = old.cap ? old.cap * 2 : 128;
        s->slots = calloc((size_t)s->cap, sizeof(*s->slots));
        if (!s->slots) {
            *s = old;
            return NULL;
        }
        for (int i = 0; i < old.cap; i++)
            if (old.slots[i])
                *slot_of(s, old.slots[i]->cp) = old.slots[i];
        free(old.slots);
    }

    FontGlyph **slot = slot_of(s, cp);
    if (!*slot) {
        FontGlyph *g = make_glyph(f, s, cp);
        if (!g)
            return cp == '?' ? NULL : font_glyph(face, px, '?');
        *slot = g;
        s->count++;
    }
    return *slot;
}

int font_ascent(int face, int px)
{
    Size *s = size_of(face, px);
    return s ? s->ascent : px;
}

int font_line_height(int face, int px)
{
    Size *s = size_of(face, px);
    return s ? s->line_h : px;
}
