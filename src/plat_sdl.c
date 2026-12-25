/* The program's back end: an SDL 3 window, sound device, keyboard, mouse
 * and game controller, and the system's file dialog. */
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#ifdef _WIN32
#include <windows.h>
#endif

#include "plat.h"

#define APP_NAME        "PCMozi"
#define START_W         960
#define START_H         640
#define MIN_W           320
#define MIN_H           200
#define QUEUE_FRAMES    960         /* sound waiting in our queue at most: 20 ms */
#define POINTER_REST_US 2000000     /* the pointer hides after this long without moving */

static SDL_Window      *g_window;
static SDL_Renderer    *g_renderer;
static SDL_Texture     *g_texture;
static uint32_t        *g_buf;
static int              g_w, g_h;
static uint64_t         g_last_flip;

static SDL_AudioStream *g_audio;
static uint64_t         g_fake_start, g_fake_frames;    /* the clock of the missing sound device */

static SDL_Gamepad     *g_gamepad;
static unsigned         g_tapped;       /* buttons that went down since the last plat_pad() */
static unsigned         g_mouse;        /* MOUSE_* since the last plat_mouse() */
static int              g_ptr_x, g_ptr_y;               /* where the pointer is, in our pixels */
static SDL_AtomicInt    g_quit;
static uint64_t         g_pointer_moved;
static int              g_pointer_hidden;

static SDL_Mutex       *g_dialog_lock;
static int              g_dialog_state; /* 0 = none, 1 = open, 2 = a file, 3 = closed without one */
static char             g_dialog_path[2048];
static char             g_dialog_dir[2048];             /* where the last file was: the dialog starts there */

uint64_t plat_time_us(void) { return SDL_GetTicksNS() / 1000; }
void plat_sleep_us(unsigned us) { SDL_DelayNS((Uint64)us * 1000); }

/* --- picture -------------------------------------------------------------- */

/* Makes the buffer and the texture for a picture of w x h. Returns 0 on success. */
static int set_size(int w, int h)
{
    if (w < 1) w = 1;
    if (h < 1) h = 1;

    uint32_t *buf = calloc((size_t)w * h, sizeof(*buf));
    SDL_Texture *texture = SDL_CreateTexture(g_renderer, SDL_PIXELFORMAT_XRGB8888,
                                             SDL_TEXTUREACCESS_STREAMING, w, h);
    if (!buf || !texture) {
        free(buf);
        if (texture)
            SDL_DestroyTexture(texture);
        return -1;
    }
    SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_NEAREST);   /* one dot of ours is one dot of the window */
    free(g_buf);
    if (g_texture)
        SDL_DestroyTexture(g_texture);
    g_buf = buf;
    g_texture = texture;
    g_w = w;
    g_h = h;
    return 0;
}

int plat_init(void)
{
    SDL_SetAppMetadata(APP_NAME, NULL, NULL);
    SDL_SetHint(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES, "512");
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        SDL_Log("SDL_Init: %s", SDL_GetError());
        return -1;
    }
    /* The window starts as large as the system's size setting asks for. */
    float scale = SDL_GetDisplayContentScale(SDL_GetPrimaryDisplay());
    if (scale < 0.5f || scale > 4.0f)
        scale = 1.0f;
    if (!SDL_CreateWindowAndRenderer(APP_NAME, (int)(START_W * scale + 0.5f), (int)(START_H * scale + 0.5f),
                                     SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY,
                                     &g_window, &g_renderer)) {
        SDL_Log("window: %s", SDL_GetError());
        return -1;
    }
    SDL_SetWindowMinimumSize(g_window, (int)(MIN_W * scale), (int)(MIN_H * scale));
    SDL_SetRenderVSync(g_renderer, 1);

    int w = START_W, h = START_H;
    SDL_GetWindowSizeInPixels(g_window, &w, &h);
    if (set_size(w, h) != 0)
        return -1;
    g_dialog_lock = SDL_CreateMutex();
    g_pointer_moved = plat_time_us();

    /* Sound and controllers are welcome but not needed. Without a sound
     * device the film plays silently at its proper speed. */
    if (SDL_InitSubSystem(SDL_INIT_AUDIO)) {
        const SDL_AudioSpec spec = { SDL_AUDIO_S16, 2, AUDIO_RATE };
        g_audio = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, NULL, NULL);
        if (g_audio)
            SDL_ResumeAudioStreamDevice(g_audio);
    }
    if (!g_audio)
        SDL_Log("no sound: %s", SDL_GetError());
    SDL_InitSubSystem(SDL_INIT_GAMEPAD);
    SDL_DisableScreenSaver();
    return 0;
}

void plat_shutdown(void)
{
    /* What is queued ends in silence (the player sees to that). Let it be
     * played before the device goes: a device closed in the middle of a
     * sound is heard. */
    if (g_audio) {
        for (int i = 0; i < 100 && SDL_GetAudioStreamQueued(g_audio) > 0; i++)
            SDL_Delay(2);
        SDL_Delay(60);                              /* the device's own buffer */
        SDL_DestroyAudioStream(g_audio);
        g_audio = NULL;
    }
    SDL_Quit();
}

double plat_scale(void)
{
    float scale = g_window ? SDL_GetWindowDisplayScale(g_window) : 0.0f;
    return scale < 0.5f || scale > 4.0f ? 1.0 : scale;
}

int plat_width(void)  { return g_w; }
int plat_height(void) { return g_h; }
uint32_t *plat_backbuffer(void) { return g_buf; }

void plat_flip(void)
{
    SDL_UpdateTexture(g_texture, NULL, g_buf, g_w * (int)sizeof(*g_buf));
    SDL_SetRenderDrawColor(g_renderer, 0, 0, 0, 255);
    SDL_RenderClear(g_renderer);
    SDL_RenderTexture(g_renderer, g_texture, NULL, NULL);
    SDL_RenderPresent(g_renderer);

    /* Where there is no vertical sync to wait for (a hidden window, some
     * drivers), loops that draw must still not run flat out. */
    uint64_t now = plat_time_us();
    if (now - g_last_flip < 4000)
        plat_sleep_us((unsigned)(4000 - (now - g_last_flip)));
    g_last_flip = plat_time_us();

    int w = g_w, h = g_h;
    if (SDL_GetWindowSizeInPixels(g_window, &w, &h) && (w != g_w || h != g_h) && w > 0 && h > 0)
        set_size(w, h);
}

void plat_title(const char *text)
{
    char title[600];

    if (text && text[0])
        snprintf(title, sizeof(title), "%s - " APP_NAME, text);
    else
        snprintf(title, sizeof(title), APP_NAME);
    SDL_SetWindowTitle(g_window, title);
}

/* --- sound ---------------------------------------------------------------- */

void plat_audio_write(const int16_t *pcm)
{
    if (g_audio) {
        while (!SDL_GetAtomicInt(&g_quit) &&
               SDL_GetAudioStreamQueued(g_audio) > QUEUE_FRAMES * 4)
            SDL_Delay(1);
        SDL_PutAudioStreamData(g_audio, pcm, AUDIO_GRAIN * 4);
        return;
    }

    /* No device: take the sound at the speed a device would. */
    uint64_t now = plat_time_us();
    if (g_fake_frames == 0)
        g_fake_start = now;
    g_fake_frames += AUDIO_GRAIN;
    uint64_t played_until = g_fake_start + g_fake_frames * 1000000u / AUDIO_RATE;
    if (played_until < now) {                       /* ran dry (pause): a device does not catch up */
        g_fake_start += now - played_until;
        played_until = now;
    }
    uint64_t slack = 2u * AUDIO_GRAIN * 1000000u / AUDIO_RATE;
    if (played_until > now + slack)
        plat_sleep_us((unsigned)(played_until - now - slack));
}

/* --- keys, mouse, controller ------------------------------------------------ */

static void toggle_full_screen(void)
{
    SDL_SetWindowFullscreen(g_window, !(SDL_GetWindowFlags(g_window) & SDL_WINDOW_FULLSCREEN));
}

static unsigned key_button(SDL_Scancode code)
{
    switch (code) {
    case SDL_SCANCODE_UP:       return PAD_UP;
    case SDL_SCANCODE_DOWN:     return PAD_DOWN;
    case SDL_SCANCODE_LEFT:     return PAD_LEFT;
    case SDL_SCANCODE_RIGHT:    return PAD_RIGHT;
    case SDL_SCANCODE_RETURN:
    case SDL_SCANCODE_KP_ENTER: return PAD_CROSS;
    case SDL_SCANCODE_ESCAPE:
    case SDL_SCANCODE_SPACE:    return PAD_CIRCLE;
    case SDL_SCANCODE_I:        return PAD_TRIANGLE;
    case SDL_SCANCODE_A:        return PAD_SQUARE;
    case SDL_SCANCODE_PAGEDOWN: return PAD_L1;
    case SDL_SCANCODE_PAGEUP:   return PAD_R1;
    case SDL_SCANCODE_S:        return PAD_OPTIONS;
    case SDL_SCANCODE_HOME:     return PAD_HOME;
    case SDL_SCANCODE_H:        return PAD_FLIP_H;
    case SDL_SCANCODE_V:        return PAD_FLIP_V;
    case SDL_SCANCODE_F12:      return PAD_SHOT;
    default:                    return 0;
    }
}

static unsigned gamepad_button(int button)
{
    switch (button) {
    case SDL_GAMEPAD_BUTTON_DPAD_UP:        return PAD_UP;
    case SDL_GAMEPAD_BUTTON_DPAD_DOWN:      return PAD_DOWN;
    case SDL_GAMEPAD_BUTTON_DPAD_LEFT:      return PAD_LEFT;
    case SDL_GAMEPAD_BUTTON_DPAD_RIGHT:     return PAD_RIGHT;
    case SDL_GAMEPAD_BUTTON_SOUTH:          return PAD_CROSS;
    case SDL_GAMEPAD_BUTTON_EAST:           return PAD_CIRCLE;
    case SDL_GAMEPAD_BUTTON_NORTH:          return PAD_TRIANGLE;
    case SDL_GAMEPAD_BUTTON_WEST:           return PAD_SQUARE;
    case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER:  return PAD_L1;
    case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: return PAD_R1;
    case SDL_GAMEPAD_BUTTON_START:          return PAD_OPTIONS;
    case SDL_GAMEPAD_BUTTON_BACK:           return PAD_HOME;
    default:                                return 0;
    }
}

/* Takes over the pointer's place from an event: window units to our pixels. */
static void pointer_at(float x, float y)
{
    int ww = 0, wh = 0;

    if (SDL_GetWindowSize(g_window, &ww, &wh) && ww > 0 && wh > 0) {
        g_ptr_x = (int)(x * g_w / ww);
        g_ptr_y = (int)(y * g_h / wh);
    }
}

static void pointer_show(void)
{
    g_pointer_moved = plat_time_us();
    if (g_pointer_hidden) {
        SDL_ShowCursor();
        g_pointer_hidden = 0;
    }
}

unsigned plat_pad(void)
{
    SDL_Event e;
    unsigned held = 0;

    while (SDL_PollEvent(&e)) {
        switch (e.type) {
        case SDL_EVENT_QUIT:
            SDL_SetAtomicInt(&g_quit, 1);
            break;
        case SDL_EVENT_KEY_DOWN:
            if (e.key.repeat)
                break;
            if (e.key.mod & (SDL_KMOD_ALT | SDL_KMOD_CTRL | SDL_KMOD_GUI)) {
                if (e.key.scancode == SDL_SCANCODE_RETURN && (e.key.mod & SDL_KMOD_ALT))
                    toggle_full_screen();
                break;                              /* the system's own combinations are not ours */
            }
            if (e.key.scancode == SDL_SCANCODE_F || e.key.scancode == SDL_SCANCODE_F11)
                toggle_full_screen();
            else if (e.key.scancode == SDL_SCANCODE_F3)
                plat_open_dialog();
            else if (e.key.scancode == SDL_SCANCODE_Q)
                SDL_SetAtomicInt(&g_quit, 1);
            else
                g_tapped |= key_button(e.key.scancode);
            break;
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
            pointer_show();
            pointer_at(e.button.x, e.button.y);
            if (e.button.button == SDL_BUTTON_LEFT) {
                if (e.button.clicks == 2)
                    toggle_full_screen();
                g_mouse |= MOUSE_CLICKED;
            } else if (e.button.button == SDL_BUTTON_RIGHT) {
                g_mouse |= MOUSE_RIGHT;
            }
            break;
        case SDL_EVENT_MOUSE_MOTION:
            pointer_show();
            pointer_at(e.motion.x, e.motion.y);
            g_mouse |= MOUSE_MOVED;
            break;
        case SDL_EVENT_WINDOW_MOUSE_LEAVE:          /* gone from the window: it is nowhere of ours */
            g_ptr_x = g_ptr_y = -1;
            g_mouse |= MOUSE_MOVED;
            break;
        case SDL_EVENT_MOUSE_WHEEL:
            if (e.wheel.y > 0)
                g_mouse |= MOUSE_WHEEL_UP;
            else if (e.wheel.y < 0)
                g_mouse |= MOUSE_WHEEL_DOWN;
            break;
        case SDL_EVENT_GAMEPAD_ADDED:
            if (!g_gamepad)
                g_gamepad = SDL_OpenGamepad(e.gdevice.which);
            break;
        case SDL_EVENT_GAMEPAD_REMOVED:
            if (g_gamepad && SDL_GetGamepadID(g_gamepad) == e.gdevice.which) {
                SDL_CloseGamepad(g_gamepad);
                g_gamepad = NULL;
            }
            break;
        case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
            g_tapped |= gamepad_button(e.gbutton.button);
            break;
        default:
            break;
        }
    }

    if (!g_pointer_hidden && plat_time_us() - g_pointer_moved > POINTER_REST_US) {
        SDL_HideCursor();
        g_pointer_hidden = 1;
    }

    /* What is held now, and what was pressed and let go between two calls. */
    int count = 0;
    const bool *keys = SDL_GetKeyboardState(&count);
    if (!(SDL_GetModState() & (SDL_KMOD_ALT | SDL_KMOD_CTRL | SDL_KMOD_GUI)))
        for (int code = 0; code < count; code++)
            if (keys[code])
                held |= key_button((SDL_Scancode)code);
    if (g_gamepad)
        for (int b = 0; b < SDL_GAMEPAD_BUTTON_COUNT; b++)
            if (SDL_GetGamepadButton(g_gamepad, (SDL_GamepadButton)b))
                held |= gamepad_button(b);
    held |= g_tapped;
    g_tapped = 0;
    return held;
}

unsigned plat_mouse(int *x, int *y)
{
    unsigned did = g_mouse;

    g_mouse = 0;
    *x = g_ptr_x;
    *y = g_ptr_y;
    return did;
}

int plat_quit(void) { return SDL_GetAtomicInt(&g_quit); }

void plat_fit_window(int w, int h)
{
    SDL_WindowFlags flags = SDL_GetWindowFlags(g_window);
    SDL_Rect room;
    int top = 0, left = 0, bottom = 0, right = 0, x = 0, y = 0;
    float density = SDL_GetWindowPixelDensity(g_window);

    if (w < 1 || h < 1 || (flags & (SDL_WINDOW_FULLSCREEN | SDL_WINDOW_MAXIMIZED)))
        return;
    if (density <= 0.0f)
        density = 1.0f;
    double ww = w / density, wh = h / density;      /* our pixels to window units */

    /* No larger than the screen has room for, the window's frame included. */
    if (SDL_GetDisplayUsableBounds(SDL_GetDisplayForWindow(g_window), &room)) {
        SDL_GetWindowBordersSize(g_window, &top, &left, &bottom, &right);
        double max_w = room.w - left - right, max_h = room.h - top - bottom;
        double k = 1.0;
        if (max_w > 0 && ww > max_w) k = max_w / ww;
        if (max_h > 0 && wh * k > max_h) k = max_h / wh;
        ww *= k;
        wh *= k;
    } else {
        room.w = 0;
    }
    int iw = (int)(ww + 0.5), ih = (int)(wh + 0.5);
    if (iw < MIN_W) iw = MIN_W;
    if (ih < MIN_H) ih = MIN_H;

    /* A window that grows must not hang over the edge of its screen. It is
     * moved first: a window that reaches into the next screen while it is
     * resized may be handed over to that screen. */
    if (room.w > 0 && SDL_GetWindowPosition(g_window, &x, &y)) {
        int nx = x, ny = y;
        if (nx + iw + right > room.x + room.w) nx = room.x + room.w - iw - right;
        if (ny + ih + bottom > room.y + room.h) ny = room.y + room.h - ih - bottom;
        if (nx < room.x + left) nx = room.x + left;
        if (ny < room.y + top) ny = room.y + top;
        if (nx != x || ny != y)
            SDL_SetWindowPosition(g_window, nx, ny);
    }
    SDL_SetWindowSize(g_window, iw, ih);
}

/* --- file dialog -------------------------------------------------------------- */

/* Called by SDL when the dialog is done, possibly from another thread. */
static void dialog_done(void *userdata, const char *const *files, int filter)
{
    (void)userdata; (void)filter;

    SDL_LockMutex(g_dialog_lock);
    if (files && files[0]) {
        snprintf(g_dialog_path, sizeof(g_dialog_path), "%s", files[0]);
        g_dialog_state = 2;
    } else {
        if (!files)
            SDL_Log("file dialog: %s", SDL_GetError());
        g_dialog_state = 3;
    }
    SDL_UnlockMutex(g_dialog_lock);
}

void plat_open_dialog(void)
{
    static const SDL_DialogFileFilter filters[] = {
        { "Videos", "mkv;mp4;m4v;avi;webm;mov;ts;m2ts;mpg;mpeg;vob;flv;wmv;ogv;3gp" },
        { "All files", "*" },
    };
    int open;

    SDL_LockMutex(g_dialog_lock);
    open = g_dialog_state == 1;
    if (!open)
        g_dialog_state = 1;
    SDL_UnlockMutex(g_dialog_lock);
    if (open)
        return;
    pointer_show();
    SDL_ShowOpenFileDialog(dialog_done, NULL, g_window, filters, 2,
                           g_dialog_dir[0] ? g_dialog_dir : NULL, false);
}

int plat_dialog_ready(void)
{
    SDL_LockMutex(g_dialog_lock);
    int ready = g_dialog_state == 2;
    SDL_UnlockMutex(g_dialog_lock);
    return ready;
}

int plat_dialog_result(char *out, int out_size)
{
    int result = 0;

    SDL_LockMutex(g_dialog_lock);
    if (g_dialog_state == 2) {
        snprintf(out, (size_t)out_size, "%s", g_dialog_path);
        result = 1;
    } else if (g_dialog_state == 3) {
        result = -1;
    }
    if (result)
        g_dialog_state = 0;
    SDL_UnlockMutex(g_dialog_lock);

    if (result > 0) {                               /* next time the dialog starts in this folder */
        snprintf(g_dialog_dir, sizeof(g_dialog_dir), "%s", out);
        char *slash = strrchr(g_dialog_dir, '/'), *back = strrchr(g_dialog_dir, '\\');
        if (back && (!slash || back > slash))
            slash = back;
        if (slash)
            slash[1] = '\0';
        else
            g_dialog_dir[0] = '\0';
    }
    return result;
}

/* --- files ---------------------------------------------------------------- */

void plat_video_size(int w, int h) { (void)w; (void)h; }      /* a window has no screen modes */

FILE *plat_fopen(const char *path, const char *mode)
{
#ifdef _WIN32
    wchar_t wpath[2048], wmode[16];

    if (!MultiByteToWideChar(CP_UTF8, 0, path, -1, wpath, 2048) ||
        !MultiByteToWideChar(CP_UTF8, 0, mode, -1, wmode, 16))
        return NULL;
    return _wfopen(wpath, wmode);
#else
    return fopen(path, mode);
#endif
}

/* The system's folder for screenshots; where there is none, the one for
 * pictures; without that, the program's own folder. */
const char *plat_shots_dir(void)
{
    static char dir[1024];

    if (!dir[0]) {
        const char *folder = SDL_GetUserFolder(SDL_FOLDER_SCREENSHOTS);
        if (!folder)
            folder = SDL_GetUserFolder(SDL_FOLDER_PICTURES);
        if (folder && SDL_CreateDirectory(folder))      /* true as well if it is there already */
            snprintf(dir, sizeof(dir), "%s", folder);
        else
            snprintf(dir, sizeof(dir), "%s", plat_data_dir());
    }
    return dir;
}

const char *plat_data_dir(void)
{
    static char dir[1024];

    if (!dir[0]) {
        char *pref = SDL_GetPrefPath(NULL, APP_NAME);   /* made if it is not there */
        snprintf(dir, sizeof(dir), "%s", pref ? pref : "./");
        SDL_free(pref);
    }
    return dir;
}
