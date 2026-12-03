/* What the overlay and the menu are drawn with: text in the menu font (Noto
 * Sans) at any pixel size, and a few shapes. */
#ifndef UI_H
#define UI_H

#include <stddef.h>
#include <stdint.h>

/* The height that things belonging to the picture (subtitles) are measured
 * from: the picture's own height, or less if the picture is narrower than
 * 16:9, so that nothing grows wider than a narrow window. */
int  ui_picture_ref(int fb_w, int fb_h);

/* The height that the menu and the overlay are measured from. It follows
 * the system's size setting (see plat_scale), not the window: they look
 * the same in a small window and in full screen. Only a window too small
 * for them makes them smaller. */
int  ui_ref(int fb_w, int fb_h);

/* Draws one line of UTF-8 text, `px` pixels high, standing on the line
 * y = baseline. Returns the x position after the last character. */
int  ui_text(uint32_t *fb, int fb_w, int fb_h, int x, int baseline, int px,
             const char *text, uint32_t colour);
int  ui_text_width(int px, const char *text);

/* Copies text to out; if it is wider than max_w, it is cut and ends in "…". */
void ui_fit(int px, const char *text, int max_w, char *out, size_t out_size);

/* Darkens a rectangle: every pixel keeps `keep`/256 of its brightness. */
void ui_dim(uint32_t *fb, int fb_w, int fb_h, int x, int y, int w, int h, int keep);

/* Draws the outline of a rectangle, `thick` pixels wide, inside x, y, w, h. */
void ui_frame(uint32_t *fb, int fb_w, int fb_h, int x, int y, int w, int h, int thick, uint32_t colour);

/* Fills the whole buffer with a picture of another size, stretched. */
void ui_stretch(uint32_t *fb, int fb_w, int fb_h, const uint32_t *src, int src_w, int src_h);

#endif
