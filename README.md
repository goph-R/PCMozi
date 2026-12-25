# PCMozi

A small video player for Linux and Windows: one window, one video. It is the
player part of [Orbis Mozi](https://github.com/goph-R/OrbisMozi), the video
player for the PlayStation 4, with a window around it. The player itself is
shared: it is Orbis Mozi's `player/` folder, taken in here as a git
submodule (`orbismozi/`); this repository adds the window, the start picture
and the file dialog.

It runs on Linux. A Windows build is planned for later. The plan and its
state are in [PLAN.md](PLAN.md).

## Build (Linux)

```sh
sudo apt install cmake ninja-build gcc pkg-config \
                 libavcodec-dev libavformat-dev libswscale-dev libswresample-dev libavutil-dev \
                 libasound2-dev libpulse-dev libpipewire-0.3-dev \
                 libxcursor-dev libxrandr-dev libxi-dev libxss-dev libxfixes-dev libxtst-dev
git submodule update --init          # the shared player, once after cloning
cmake -S . -B build -G Ninja
cmake --build build
```

To build against another copy of the player (a working copy of Orbis Mozi,
for a change that touches both), add `-DMOZI_PLAYER=/path/to/OrbisMozi/player`
to the first `cmake` line.

SDL 3 is used if it is installed; otherwise the first build downloads it and
builds it into the program.

## Use

```sh
build/pcmozi film.mkv      # plays the file, ends with it
build/pcmozi               # start picture; F3 opens the file dialog
```

| Key | Controller | While playing | In a menu |
|---|---|---|---|
| Left / Right | D-pad left / right | 10 seconds back / forward | |
| Page Down / Page Up | L1 / R1 | 10 minutes back / forward | |
| Home | Back | back to the start | |
| Up / Down, mouse wheel | D-pad up / down | volume | move |
| Space, Esc, right click | Circle | pause and open the menu | back, on with the video |
| Enter | Cross | show the overlay | choose |
| A | Square | next audio track | |
| S | OPTIONS | next subtitle, then off | |
| I | Triangle | diagnostics line | |
| H / V | | flip the picture horizontally / vertically | |
| F12 | | screenshot | |
| F3 | | open another video | open another video |
| F, F11, Alt+Enter, double click | | full screen on / off | full screen on / off |
| Q, closing the window | | quit, position remembered | quit |

A screenshot is the video's picture in its own size, as a PNG file, without
the overlay or subtitles. It goes to the system's folder for screenshots or,
where there is none, to the one for pictures, named after the video and the
position, like `Film 0-41-07.png`.

The mouse: moving it to the bottom of the window (from the position bar's
place down to the edge) shows the overlay until it moves away again, and a
click on the position bar jumps to that place of the video. In the menu the line under the pointer is chosen
with a click, the wheel moves a long list, and a click beside the menu goes
back.

The pause menu:

| Line | What it does |
|---|---|
| Subtitles | off, the subtitle file, or one of the tracks |
| Audio | one of the audio tracks |
| Picture | Screenshot; Fit, Fill or Stretch; Flip horizontally and Flip vertically, each no / yes |
| Fit window: no / yes | yes: the window takes the video's own size, now and whenever a video starts (smaller if the screen has no room) |
| Repeat: no / yes | yes: the video starts again at its end |
| Help | the keys |

"Fit window" and "Repeat" are remembered for the next run.

The window's first size, the menu and the overlay follow the system's
setting for the size of texts (100%, 150%, 200%...). "Fit window" does not:
it shows the video dot for dot.

An `.srt` file with the video's name beside it is used as its subtitle.

The video played last (`resume.txt`), the settings (`settings.txt`) and the
log of the last run (`log.txt`) are kept in `~/.local/share/PCMozi`.

## Test program

`build/pcmozi_test` is the same player without a window or a sound card: keys
come from a script, pictures and sound go to files. The settings are
described at the top of `orbismozi/player/test/plat_null.c`.

## Licences

PCMozi is under the [MIT licence](LICENSE). It uses FFmpeg (LGPL or GPL,
depending on the build), SDL 3 (zlib), stb_truetype and stb_image (public
domain), and two fonts that are linked into the program: DejaVu Sans Bold
(Bitstream Vera licence) and Noto Sans (SIL Open Font License 1.1). Their
licence texts are beside them, in `orbismozi/player/fonts`.
