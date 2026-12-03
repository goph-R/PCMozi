/* A dialog over a standing picture: a list to choose from, or a page of
 * text. Used over a paused video. Its sizes follow the window, also while
 * it is open. */
#ifndef MENU_H
#define MENU_H

#include <stdint.h>

/* The picture behind the dialog, already dimmed, in the size the window had
 * when it was taken; it is stretched if the window has changed since. */
typedef struct {
    const uint32_t *px;
    int             w, h;
} Still;

/* Shows `count` lines under a title and lets the user pick one with up,
 * down and cross, or with the mouse. Returns the line picked, or -1 for
 * circle, a right click, a click beside the dialog, or when the menu has
 * to make room (see plat_leave). */
int  menu_pick(const Still *still, const char *title, const char *const *items, int count, int selected);

/* Shows a two-column table (left[i] beside right[i]) until cross, circle
 * or a click. */
void menu_table(const Still *still, const char *title, const char *const *left,
                const char *const *right, int count);

#endif
