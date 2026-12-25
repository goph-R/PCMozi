/* Start-up and the main loop. With a file as the first argument: play it
 * and end. Without one: show the start picture until a file is chosen (F3
 * opens the file dialog), play it, and come back to the start picture. A
 * file chosen while another one plays is played next in both cases. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef USE_SDL_MAIN
#include <SDL3/SDL_main.h>      /* on Windows: arguments arrive as UTF-8 */
#endif

#include "osd.h"
#include "plat.h"
#include "player.h"
#include "start.h"

#ifndef APP_VERSION
#define APP_VERSION "dev"
#endif

/* What the shared player is told about this program: a window that can
 * take the video's size, and the keys of a keyboard. */
static const char *const HELP_KEYS[] = { "Left / Right", "Page Down / Page Up", "Home", "Up / Down, wheel",
                                         "Space, Esc, right click", "A", "S", "I", "H / V", "F12",
                                         "F, F11", "F3" };
static const char *const HELP_DOES[] = { "10 seconds back / forward", "10 minutes back / forward",
                                         "Back to the start", "Volume", "Pause, this menu", "Next audio track",
                                         "Next subtitle", "Diagnostics line", "Flip horizontally / vertically",
                                         "Screenshot", "Full screen", "Open a video" };
static const PlayerSetup SETUP = {
    .menu = PLAYER_MENU_FIT_WINDOW,
    .help_keys = HELP_KEYS,
    .help_does = HELP_DOES,
    .help_count = 12,
};

/* Shows the log until a button is pressed: the reason a file did not play
 * would otherwise be lost. */
static void show_log_until_button(void)
{
    unsigned prev = plat_pad();

    osd_log("press Enter to go on");
    while (!plat_leave()) {
        osd_show_log();
        unsigned pad = plat_pad();
        if ((pad & ~prev) & (PAD_CROSS | PAD_CIRCLE))
            return;
        prev = pad;
    }
}

static void play(const char *path, double max_seconds)
{
    const char *slash = strrchr(path, '/'), *back = strrchr(path, '\\');
    const char *name = back && (!slash || back > slash) ? back + 1 : slash ? slash + 1 : path;
    PlayerStats stats;

    plat_title(name);
    osd_log("playing %s", path);
    int rc = player_run(path, max_seconds, &stats);
    osd_log(rc == 0 ? "playback finished" : "playback failed");
    osd_log("played %.1f s, %d frames shown, %d dropped, convert %.1f ms/frame, worst a/v offset %.0f ms",
            stats.seconds_played, stats.frames_shown, stats.frames_dropped,
            stats.avg_convert_ms, stats.max_abs_av_diff_ms);
    if (rc != 0)
        show_log_until_button();
    plat_title(NULL);
}

/* The start picture, until a file was chosen in the file dialog. Returns
 * 1 with the file in path, 0 when the program should end. */
static int pick_file(char *path, int path_size)
{
    while (!plat_quit()) {
        start_draw(plat_backbuffer(), plat_width(), plat_height());
        plat_flip();
        plat_pad();
        if (plat_dialog_result(path, path_size) > 0)
            return 1;
    }
    return 0;
}

int main(int argc, char **argv)
{
    char path[2048], log_path[1100];

    setvbuf(stdout, NULL, _IONBF, 0);

    if (plat_init() != 0) {
        fprintf(stderr, "cannot open the window\n");
        return 1;
    }
    player_setup(&SETUP);
    snprintf(log_path, sizeof(log_path), "%slog.txt", plat_data_dir());
    osd_log_to_file(log_path);
    osd_log("PCMozi " APP_VERSION " - window %dx%d, system scale %.2f", plat_width(), plat_height(), plat_scale());

    int have = argc > 1;
    if (have)
        snprintf(path, sizeof(path), "%s", argv[1]);
    while (!plat_quit()) {
        if (!have && (argc > 1 || !pick_file(path, sizeof(path))))
            break;
        play(path, argc > 2 && have == 1 ? atof(argv[2]) : 0);
        have = plat_dialog_result(path, sizeof(path)) > 0 ? 2 : 0;   /* chosen with F3 meanwhile */
    }
    plat_shutdown();
    return 0;
}
