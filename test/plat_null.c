/* Back end for tests: no window, no sound card.
 * - "Display": two memory buffers, flips paced at 60 Hz.
 * - "Audio device": consumes samples in real time like a sound card would.
 * Environment:
 *   PLAYER_DUMP_DIR   write every 240th shown frame there as PPM
 *   PLAYER_DUMP_EVERY write every Nth frame instead of every 240th
 *   PLAYER_WAV        write all audio to this WAV file
 *   PLAYER_SIZE       WxH of the fake window (default 960x640)
 *   PLAYER_SCALE      the system's size setting (default 1)
 *   PLAYER_RESIZE     "ms:WxH ms:WxH ...": the window gets that size so many
 *                     milliseconds after the start
 *   PLAYER_KEYS       scripted buttons, e.g. "d d x 5000 o": u d l r = arrows,
 *                     x o t s = cross (Enter), circle (Esc), triangle (I), square (A),
 *                     p = OPTIONS (S), L R = L1/R1 (Page Down / Up), h = Home,
 *                     H V = flip horizontally / vertically,
 *                     f = F3 (the file dialog), w W = the mouse wheel down / up,
 *                     mX:Y cX:Y kX:Y = the pointer moves to, clicks at, right
 *                     clicks at X, Y thousandths of the window's width and
 *                     height (plain m c k: where it is), a number = wait that
 *                     many milliseconds. Each press takes 300 ms. When the
 *                     script ends, the program is asked to end (as if the
 *                     window was closed).
 *   PLAYER_PICK       the file the "file dialog" answers with; without it the
 *                     dialog is cancelled
 *   PLAYER_FIT        1: plat_fit_window() resizes the fake window (never larger
 *                     than 1920x1080)
 *   PLAYER_DATA       folder for the program's own files (default: the current one) */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "../src/plat.h"

static int       g_w = 960, g_h = 640;
static int       g_quit;
static int       g_want_w, g_want_h;                /* asked for by plat_fit_window() */
static uint64_t  g_start;
static uint32_t *g_buf[2];
static int       g_back;
static uint64_t  g_next_vsync;
static long      g_flips;
static FILE     *g_wav;
static uint64_t  g_audio_start;
static uint64_t  g_audio_frames;

uint64_t plat_time_us(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000u + ts.tv_nsec / 1000;
}

void plat_sleep_us(unsigned us) { usleep(us); }

static void wav_header(FILE *f, uint32_t frames)
{
    uint32_t v32; uint16_t v16;
    fwrite("RIFF", 4, 1, f); v32 = 36 + frames * 4; fwrite(&v32, 4, 1, f);
    fwrite("WAVEfmt ", 8, 1, f); v32 = 16; fwrite(&v32, 4, 1, f);
    v16 = 1; fwrite(&v16, 2, 1, f); v16 = 2; fwrite(&v16, 2, 1, f);
    v32 = AUDIO_RATE; fwrite(&v32, 4, 1, f); v32 = AUDIO_RATE * 4; fwrite(&v32, 4, 1, f);
    v16 = 4; fwrite(&v16, 2, 1, f); v16 = 16; fwrite(&v16, 2, 1, f);
    fwrite("data", 4, 1, f); v32 = frames * 4; fwrite(&v32, 4, 1, f);
}

static void finish(void)
{
    if (g_wav) {
        rewind(g_wav);
        wav_header(g_wav, (uint32_t)g_audio_frames);
        fclose(g_wav);
    }
}

int plat_init(void)
{
    const char *size = getenv("PLAYER_SIZE");
    if (size)
        sscanf(size, "%dx%d", &g_w, &g_h);
    for (int i = 0; i < 2; i++)
        g_buf[i] = calloc((size_t)g_w * g_h, 4);

    if (getenv("PLAYER_WAV")) {
        g_wav = fopen(getenv("PLAYER_WAV"), "wb");
        if (g_wav)
            wav_header(g_wav, 0);
    }
    atexit(finish);
    g_start = g_next_vsync = plat_time_us();
    return 0;
}

/* Carries out the PLAYER_RESIZE entries whose time has come. */
static void resize_if_due(void)
{
    const char *p = getenv("PLAYER_RESIZE");
    uint64_t now_ms = (plat_time_us() - g_start) / 1000;
    int w = g_w, h = g_h;

    while (p && *p) {
        unsigned long ms;
        int ew, eh, used = 0;
        if (sscanf(p, " %lu:%dx%d%n", &ms, &ew, &eh, &used) < 3 || !used)
            break;
        if (now_ms >= ms) {
            w = ew;
            h = eh;
        }
        p += used;
    }
    if (g_want_w) {
        w = g_want_w;
        h = g_want_h;
        g_want_w = 0;
    }
    if (w == g_w && h == g_h)
        return;
    for (int i = 0; i < 2; i++) {
        free(g_buf[i]);
        g_buf[i] = calloc((size_t)w * h, 4);
    }
    g_w = w;
    g_h = h;
}

void plat_shutdown(void) { }                        /* the WAV file is finished at exit */

double plat_scale(void)
{
    double scale = getenv("PLAYER_SCALE") ? atof(getenv("PLAYER_SCALE")) : 1.0;
    return scale < 0.5 || scale > 4.0 ? 1.0 : scale;
}

int plat_width(void)  { return g_w; }
int plat_height(void) { return g_h; }
uint32_t *plat_backbuffer(void) { return g_buf[g_back]; }

void plat_flip(void)
{
    const char *dir = getenv("PLAYER_DUMP_DIR");

    int every = getenv("PLAYER_DUMP_EVERY") ? atoi(getenv("PLAYER_DUMP_EVERY")) : 240;
    if (every < 1)
        every = 1;

    if (dir && g_flips % every == every / 2) {
        char name[512];
        snprintf(name, sizeof(name), "%s/frame_%05ld.ppm", dir, g_flips);
        FILE *f = fopen(name, "wb");
        if (f) {
            fprintf(f, "P6\n%d %d\n255\n", g_w, g_h);
            for (int i = 0; i < g_w * g_h; i++) {
                uint32_t p = g_buf[g_back][i];
                unsigned char rgb[3] = { p >> 16, p >> 8, p };
                fwrite(rgb, 3, 1, f);
            }
            fclose(f);
        }
    }
    g_flips++;

    /* Wait for the next 60 Hz tick. */
    uint64_t now = plat_time_us();
    while (g_next_vsync <= now)
        g_next_vsync += 16667;
    usleep((useconds_t)(g_next_vsync - now));
    g_back ^= 1;
    resize_if_due();
}

static const char *g_done;          /* the last script entry that was carried out */
static unsigned    g_mouse;
static int         g_click_x, g_click_y;
static int         g_dialog;        /* 0 = none, 1 = open, 2 = a file waits, 3 = closed without one */

/* Plays back the PLAYER_KEYS script against the clock. */
unsigned plat_pad(void)
{
    static uint64_t start;
    const char *script = getenv("PLAYER_KEYS");
    uint64_t now = plat_time_us(), t = 0;

    if (!script || g_quit)
        return 0;
    if (!start)
        start = now;
    now = (now - start) / 1000;                     /* ms since the first call */

    for (const char *p = script; *p; ) {
        while (*p == ' ')
            p++;
        if (!*p)
            break;
        if (*p >= '0' && *p <= '9') {
            t += strtoul(p, (char **)&p, 10);
            if (now < t)
                return 0;
            continue;
        }
        unsigned button = 0;
        const char *token = p;
        int cx = 0, cy = 0;
        switch (*p++) {
        case 'h': button = PAD_HOME; break;
        case 'H': button = PAD_FLIP_H; break;
        case 'V': button = PAD_FLIP_V; break;
        case 'f': case 'w': case 'W': break;
        case 'm': case 'c': case 'k': {
            int used = 0;
            cx = cy = -1;
            if (sscanf(p, "%d:%d%n", &cx, &cy, &used) == 2)
                p += used;
            else
                cx = cy = -1;
            break;
        }
        case 'u': button = PAD_UP; break;
        case 'd': button = PAD_DOWN; break;
        case 'l': button = PAD_LEFT; break;
        case 'r': button = PAD_RIGHT; break;
        case 'x': button = PAD_CROSS; break;
        case 'o': button = PAD_CIRCLE; break;
        case 't': button = PAD_TRIANGLE; break;
        case 's': button = PAD_SQUARE; break;
        case 'p': button = PAD_OPTIONS; break;
        case 'L': button = PAD_L1; break;
        case 'R': button = PAD_R1; break;
        }
        if (now < t + 100) {
            if (token > g_done) {                   /* things that happen once */
                g_done = token;
                if (*token == 'f')
                    plat_open_dialog();
                if (strchr("mck", *token) && cx >= 0) {
                    g_click_x = cx * g_w / 1000;
                    g_click_y = cy * g_h / 1000;
                }
                if (*token == 'm') g_mouse |= MOUSE_MOVED;
                if (*token == 'c') g_mouse |= MOUSE_CLICKED;
                if (*token == 'k') g_mouse |= MOUSE_RIGHT;
                if (*token == 'w') g_mouse |= MOUSE_WHEEL_DOWN;
                if (*token == 'W') g_mouse |= MOUSE_WHEEL_UP;
            }
            return button;
        }
        t += 300;
        if (now < t)
            return 0;
    }
    g_quit = 1;                                     /* script finished */
    return 0;
}

int plat_quit(void) { return g_quit; }

void plat_title(const char *text) { (void)text; }

unsigned plat_mouse(int *x, int *y)
{
    unsigned did = g_mouse;

    g_mouse = 0;
    *x = g_click_x;
    *y = g_click_y;
    return did;
}

void plat_fit_window(int w, int h)
{
    if (!getenv("PLAYER_FIT") || w < 1 || h < 1)
        return;
    if (w > 1920) { h = h * 1920 / w; w = 1920; }
    if (h > 1080) { w = w * 1080 / h; h = 1080; }
    g_want_w = w;
    g_want_h = h;
}

void plat_open_dialog(void)
{
    if (g_dialog != 1)
        g_dialog = getenv("PLAYER_PICK") ? 2 : 3;   /* answered at once */
}

int plat_dialog_ready(void) { return g_dialog == 2; }

int plat_dialog_result(char *out, int out_size)
{
    int state = g_dialog;

    if (state < 2)
        return 0;
    g_dialog = 0;
    if (state == 3)
        return -1;
    snprintf(out, (size_t)out_size, "%s", getenv("PLAYER_PICK"));
    return 1;
}

FILE *plat_fopen(const char *path, const char *mode) { return fopen(path, mode); }

const char *plat_data_dir(void)
{
    static char dir[1024];
    const char *env = getenv("PLAYER_DATA");
    snprintf(dir, sizeof(dir), "%s/", env ? env : ".");
    return dir;
}

void plat_audio_write(const int16_t *pcm)
{
    if (g_wav)
        fwrite(pcm, 4, AUDIO_GRAIN, g_wav);

    /* Behave like a device with a two-grain buffer playing in real time. */
    uint64_t now = plat_time_us();
    if (g_audio_frames == 0)
        g_audio_start = now;
    g_audio_frames += AUDIO_GRAIN;

    uint64_t played_until = g_audio_start + g_audio_frames * 1000000u / AUDIO_RATE;
    if (played_until < now) {                       /* ran dry (pause): a device does not catch up */
        g_audio_start += now - played_until;
        played_until = now;
    }
    uint64_t slack = 2u * AUDIO_GRAIN * 1000000u / AUDIO_RATE;
    if (played_until > now + slack)
        usleep((useconds_t)(played_until - now - slack));
}
