/* Platform interface: everything the player needs from the machine.
 * Implemented by src/plat_sdl.c (the program) and test/plat_null.c (tests
 * without a window or a sound card). */
#ifndef PLAT_H
#define PLAT_H

#include <stdint.h>
#include <stdio.h>

#define AUDIO_RATE   48000
#define AUDIO_GRAIN  256          /* stereo frames per plat_audio_write() */

/* Opens the window and the sound device. Returns 0 on success. */
int       plat_init(void);

/* Closes the sound device and the window, after the sound that was still
 * queued has been played. The last call before the program ends. */
void      plat_shutdown(void);

/* The size of the picture in pixels: the inside of the window. It changes
 * only inside plat_flip(), so one picture is always drawn at one size. */
int       plat_width(void);
int       plat_height(void);

/* The system's setting for the size of texts and controls on the screen
 * the window is on: 1.0 is the usual size, 2.0 twice that. It may change
 * while the program runs (another screen, another setting). */
double    plat_scale(void);

/* The buffer that is not on screen: width*height pixels, 0xAARRGGBB.
 * Treat it as write-only; what it holds after a flip is not defined. */
uint32_t *plat_backbuffer(void);

/* Shows the back buffer at the next vertical sync and waits for it, then
 * takes over the window's new size if it has one. */
void      plat_flip(void);

/* Queues AUDIO_GRAIN stereo S16 frames; blocks until there is room. */
void      plat_audio_write(const int16_t *pcm);

/* Buttons held down right now, as a mask of PAD_* bits. The names are the
 * controller's; the keyboard is mapped onto them. Also keeps the window
 * alive, so it must be called regularly from the main thread. */
#define PAD_UP        0x0001u
#define PAD_DOWN      0x0002u
#define PAD_LEFT      0x0004u
#define PAD_RIGHT     0x0008u
#define PAD_CROSS     0x0010u     /* Enter */
#define PAD_CIRCLE    0x0020u     /* Esc, Space */
#define PAD_TRIANGLE  0x0040u     /* I */
#define PAD_SQUARE    0x0080u     /* A */
#define PAD_L1        0x0100u     /* Page Down */
#define PAD_R1        0x0200u     /* Page Up */
#define PAD_OPTIONS   0x0400u     /* S */
#define PAD_HOME      0x0800u     /* Home; the controller's Back button */
#define PAD_FLIP_H    0x1000u     /* H */
#define PAD_FLIP_V    0x2000u     /* V */
unsigned  plat_pad(void);

/* What the mouse did since the last call, as seen by plat_pad(): a mask of
 * MOUSE_* bits. *x and *y are where the pointer is, in pixels of the
 * picture. */
#define MOUSE_MOVED      1u
#define MOUSE_CLICKED    2u     /* the left button */
#define MOUSE_RIGHT      4u     /* the right button */
#define MOUSE_WHEEL_UP   8u
#define MOUSE_WHEEL_DOWN 16u
unsigned  plat_mouse(int *x, int *y);

/* 1 once the user asked the program to end (window closed, Q). */
int       plat_quit(void);

/* Asks for a window whose inside is w x h pixels: a video's own size. It
 * is made smaller, in the same shape, if the screen has no room for it.
 * Nothing happens in full screen. The new size arrives with a later
 * plat_flip(), like every other. */
void      plat_fit_window(int w, int h);

/* The text in the window's title bar; NULL: the program's name alone. */
void      plat_title(const char *text);

/* Opens the system's dialog for choosing a video; nothing happens if it is
 * open already. The program goes on running meanwhile. The F3 key does the
 * same by itself, wherever the program is. */
void      plat_open_dialog(void);

/* 1 while a chosen file waits to be fetched with plat_dialog_result(). */
int       plat_dialog_ready(void);

/* 1 when whatever is going on has to make room: the program was asked to
 * end, or another file was chosen. Every loop that waits for the user has
 * to give up when it sees this. */
static inline int plat_leave(void) { return plat_quit() || plat_dialog_ready(); }

/* What became of the dialog: 1 = a file was chosen, its UTF-8 path is in
 * out; -1 = it was closed without one; 0 = still open, or never opened.
 * An answer is given once. */
int       plat_dialog_result(char *out, int out_size);

/* fopen() for a UTF-8 path, on every system. */
FILE     *plat_fopen(const char *path, const char *mode);

/* The folder for the program's own files, ending in a separator. */
const char *plat_data_dir(void);

uint64_t  plat_time_us(void);
void      plat_sleep_us(unsigned us);

#endif
