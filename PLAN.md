# PCMozi: plan

A desktop video player for Windows and Linux, made from the player part of
Orbis Mozi (`../PS4-Player`). One window, one video: the file given as the
first argument, or picked in a file open dialog.

This file is the plan. The decisions taken so far are at the end.

## State

| Step | State |
|---|---|
| 1. The core without a window | done |
| 2. The window | done on Linux |
| 3. The desktop parts | done on Linux: start picture, F3 file dialog, settings, mouse on the position bar, Fit window, Repeat |
| 4. Windows | put off: very low priority |
| 5. Papers | a short README only |

## What it will do

Everything the player part of Orbis Mozi does today:

- plays MKV, MP4, AVI, WebM and the rest through FFmpeg, sound as the master clock
- jumps of 10 seconds and 10 minutes, volume up to 200%
- the overlay: position bar, times, subtitle and audio track in use
- the pause menu: Subtitles, Audio, Picture, Fit window, Repeat, Help
- text subtitles inside the file, picture subtitles (Blu-ray, DVD, DVB), and an
  `.srt` file beside the video
- a choice between audio tracks
- picture modes: Fit, Fill, Stretch
- continuing the last video where it was left
- the diagnostics line

New, because it is a desktop program:

- a resizable window and full screen, drawn at the window's real size
- a start picture when no file was given
- keyboard control, and a game controller if one is plugged in
- the system's file open dialog
- closing the window quits and remembers the position
- the mouse: the overlay is up while the pointer is at the bottom of the window, a click on the position bar jumps there
- "Fit window" (the window takes the video's size) and "Repeat", both remembered

Left out: the file list, network shares (SMB), the share form, the on-screen
keyboard, the menu backdrop.

## Starting it

| Started as | What happens |
|---|---|
| `pcmozi film.mkv` | plays the file; quits when it ends |
| `pcmozi` | shows the start picture; F3 opens the file open dialog; after the video ends the start picture is back; Q or closing the window quits |

F3 also works while a video plays: the video goes on until a file is chosen,
then the chosen one is played.

The window opens 960x640 in both cases. The start picture is
`assets/start.png`, 960x640, linked into the program; a placeholder until the
real one is drawn. In a window of another size it is shown whole, centred, on
black.

A file that cannot be played shows the log with the reason until a key is
pressed (as Orbis Mozi does), then goes back to the start picture or quits.

## What it is built with

| Part | Choice | Why |
|---|---|---|
| Language | C11 | the player is C; it is copied, not rewritten |
| Window, sound, input, file dialog | SDL 3 | one library for all four on both systems; its file dialog is the system's own (Windows dialog; desktop portal or zenity on Linux) |
| Decoding | FFmpeg 6.1 or newer, the system's libraries | already what the player uses; a full FFmpeg plays more formats than the trimmed PS4 build |
| Text | stb_truetype with the two font files (DejaVu Sans Bold, Noto Sans) linked in | letters are drawn at whatever size the window asks for; the console's ready-made glyph files only hold two sizes |
| Start picture | stb_image | reads the PNG without depending on how FFmpeg was built |
| Threads | pthreads, as now | native on Linux; MinGW-w64 brings them on Windows |
| Build | CMake | one build description for both systems |
| Windows compiler | MinGW-w64 (MSYS2) | the code builds unchanged: pthreads, `.incbin`, GCC attributes |

SDL 3 is not packaged for Linux Mint 22, so CMake uses an installed SDL 3 if
it finds one and otherwise downloads and builds a fixed version itself.

## Where the code comes from

Copied from Orbis Mozi and then changed here. The two projects do not share
files: PCMozi can change the player freely, and fixes are carried over by hand.

| File | Change |
|---|---|
| `player.c` | SMB reading removed; no fixed screen sizes: follows the window from one picture to the next; help text and key names for the keyboard; decoder threads follow the CPU; resume file in the user's folder; reacts to the window being closed |
| `menu.c` | sizes follow the window, also while the menu is open; reacts to the window being closed |
| `extsub.c` | SMB reading removed; opens files with accented names on Windows |
| `ui.c` | text at any pixel size instead of four fixed fonts; pictures removed (the PlayStation button images are not used by the player) |
| `subfont.c` | subtitle text at any pixel size, outline as before |
| `osd.c`, `font_data.h` | the small fixed font of the log and the diagnostics line, doubled on tall windows |
| `plat.h` | `plat_set_mode()` goes; `plat_quit()` comes, true once the window was closed; the size may change at `plat_flip()` and nowhere else |

Not copied: `subfont.bin`, `uifont.bin`, `uiart.bin` and the scripts that make
them.

Written new:

| File | Role |
|---|---|
| `src/font.c` | letters from the font files at any size, kept ready per size |
| `src/plat_sdl.c` | the window, the sound device, keyboard and controller, the file dialog |
| `src/main.c` | argument or start picture and file dialog, the play loop, the log screen on failure |
| `test/plat_null.c` | no window, no sound card: scripted keys, frames and sound written to files (from `host/plat_host.c`); for automatic tests |

## How the window works

The player draws every picture at the window's real size in pixels, whatever
that is: the video is scaled once, straight to the window, and text and the
menu are drawn sharp.

Sizes follow the system's setting for the size of texts and controls (100%,
150%, 200%...):

- the window opens 960x640 times that setting, and the start picture is
  drawn as large;
- the menu, the overlay and the diagnostics line have one size times that
  setting, in a small window and in full screen alike; only a window too
  small for them makes them smaller;
- subtitles belong to the picture and grow with the window;
- "Fit window" gives the window the video's own size in real pixels, without
  that setting: one dot of the video is one dot of the screen.

The size can change only inside `plat_flip()`, so one picture is always drawn
at one size. After a change the player sets its scaling up again; an open
menu draws itself again over the stretched still picture.

- `plat_flip()` uploads the picture to a texture and presents it at the
  screen's vertical sync, then takes over a new window size if there is one.
- `plat_audio_write()` queues 256 frames of 48 kHz stereo in an SDL audio
  stream and waits while more than about 40 ms are queued, so the audio clock
  behaves as on the console.
- `plat_pad()` handles the window's events and returns the keys held as the
  same button mask the player already reads.
- While a video plays, the screen saver is held off and the mouse pointer
  hides after two seconds without movement.

Consequence: scaling and colour conversion are done on the CPU for every
pixel of the window. That is easy up to about 1440 lines; on a 4K screen in
full screen it may cost frames with 60 fps video. The diagnostics line shows
the time spent, and scaling on several threads is the remedy if it is needed.

## Controls

| Key | Controller | While playing | In a menu |
|---|---|---|---|
| Left / Right | D-pad left / right | 10 seconds back / forward | |
| Page Down / Page Up | L1 / R1 | 10 minutes back / forward | |
| Home | Back | back to the start | |
| Up / Down | D-pad up / down | volume | move |
| Space, Esc, right click | Circle | pause and open the menu | back, on with the video |
| Enter | Cross | show the overlay | choose |
| A | Square | next audio track | |
| S | OPTIONS | next subtitle, then off | |
| I | Triangle | diagnostics line | |
| H / V | | flip the picture horizontally / vertically | |
| F3 | | open another video | open another video |
| F, F11, Alt+Enter, double click | | full screen on / off | full screen on / off |
| Q, closing the window | | quit, position remembered | quit |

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
| Picture | Fit, Fill or Stretch; Flip horizontally and Flip vertically, each no / yes |
| Fit window: no / yes | yes: the window takes the video's own size, now and whenever a video starts (smaller if the screen has no room) |
| Repeat: no / yes | yes: the video starts again at its end |
| Help | the keys |

"Fit window" and "Repeat" are remembered for the next run.

## Files it keeps

In the user's own settings folder (`~/.local/share/PCMozi` on Linux,
`%APPDATA%\PCMozi` on Windows):

- `resume.txt`: the video played last and its position
- `settings.txt`: "Repeat" and "Fit window"
- `log.txt`: the log of the last run

## Steps

1. **The core without a window.** CMake project, the copied sources with SMB
   taken out, text from the font files, drawing at any size, the test back end. Done when a test video plays to the end in
   the test build and the dumped frames and sound are right, including a jump,
   a subtitle and the pause menu from a key script.
2. **The window.** `plat_sdl.c`: picture, sound, keyboard, closing. Done when
   `pcmozi film.mkv` plays in a window on Linux with sound in step, and
   resizing and full screen work.
3. **The desktop parts.** Start picture, file dialog, the play loop, settings folder, log
   screen on failure, controller, pointer hiding, screen saver, the help text.
4. **Windows.** MinGW-w64 build, file names with accents, a zip with the
   program and the FFmpeg and SDL libraries beside it.
5. **Papers.** README as a user guide, build instructions, licences,
   changelog.

Steps 1 to 3 are built and tried on Linux. Step 4 is put off; when it comes,
someone has to run the result on Windows.

## Needed to build on Linux

```sh
sudo apt install libavcodec-dev libavformat-dev libswscale-dev libswresample-dev libavutil-dev \
                 libasound2-dev libpulse-dev libpipewire-0.3-dev \
                 libxcursor-dev libxrandr-dev libxi-dev libxss-dev libxfixes-dev libxtst-dev
```

together with CMake, ninja, gcc and the X11, Wayland and OpenGL headers.
Installed on the development machine.

## Licences

PCMozi is MIT, like Orbis Mozi, and says where its player comes from. FFmpeg
is LGPL (or GPL, depending on the build that is shipped): the Windows zip
links it as separate DLLs and names the build. SDL is zlib-licensed, the stb
files are public domain. The fonts are DejaVu and Noto Sans, as before, now
as whole font files.

## Later, not in the first version

- scaling on several threads, if 4K windows need it
- hardware decoding
- dragging on the position bar
- the Windows build (step 4)
- dropping a file on the window, "Open" in the pause menu
- an icon for the window and the program
- remembering volume, picture mode and window size between runs ("Repeat" and
  "Fit window" are remembered already)
- a macOS build

## Idea: one player for Orbis Mozi and PCMozi

Not decided; written down on 2026-12-03 to come back to.

Today the two projects share no files: PCMozi's player was copied from Orbis
Mozi and has moved on. The idea is to keep the player in one place: in the
OrbisMozi repository, with PCMozi taking it in as a git submodule pinned to a
commit, so that a change in Orbis Mozi cannot break PCMozi until PCMozi
chooses to update.

Worth doing only if Orbis Mozi gets further releases and can be tested on the
console again afterwards. If it stays at 1.0.0, leave the two as they are.

The more general player is PCMozi's (any picture size, mouse, Repeat,
settings, sound without clicks), so the work is carrying that version back
into Orbis Mozi, not the other way round.

Shared (about 2,800 lines): the player, the pause menu, subtitles (text,
picture, `.srt`), the overlay, text drawing.

Stays separate:

- Orbis Mozi: the PS4 back end, the file list, network shares, the share
  form, the on-screen keyboard
- PCMozi: the SDL back end, the start picture, the file dialog

Has to become adjustable, because the two differ:

| Thing | Orbis Mozi | PCMozi | How |
|---|---|---|---|
| Reading the file | local or SMB | local | the player takes an optional "open this path" hook |
| Picture size | 720 or 1080 lines | the window | `plat_fit_window()` picks the screen mode on the PS4 |
| Pause menu lines | needs Exit | has Fit window | the back end says which lines apply |
| Help text | controller names | key names | the back end supplies the table |
| Mouse, file dialog | none | yes | the PS4 back end answers "nothing" |
| Fonts | ready-made glyph files | font files, any size | font files on both is simplest and drops two build scripts; the text on the PS4 may look slightly different |

What Orbis Mozi would gain at once: Repeat, remembered settings, sound that
does not click when it breaks off (the PS4 very likely has that click too;
not checked), and every later fix to the player.

Cost and risk: about a day of work. The logic can be checked on Linux with
the test program (Orbis Mozi's `make host`), but nothing can be run on the
PS4 from the development machine: a released, working 1.0.0 gets its player
replaced, and the test on the console is the main risk.

In two steps, so that Orbis Mozi is confirmed on the console before PCMozi
depends on it:

1. Move the shared player into Orbis Mozi (PCMozi's version, with the
   adjustable parts above); test on the PS4.
2. Switch PCMozi to the submodule and delete its own copies.

## Decisions

1. SDL 3, built by CMake when it is not installed.
2. The sources are copied; the two projects share no files.
3. The picture is drawn at the window's real size. Resizing the window to the
   video's size comes later.
4. The Windows build uses MinGW-w64.
5. Space opens the pause menu, like Esc.
6. Without an argument the program shows a 960x640 start picture.

7. No file dialog at the start: the picture is enough, F3 opens the dialog.
8. Home goes back to the start; the menu has "Repeat" in the place of
   "Rewind", no "Continue", and "Fit window" after "Picture".
9. The Windows build is put off.
10. The window, the menu and the overlay follow the system's size setting;
    "Fit window" does not.
11. No "Exit" in the pause menu: closing the window (or Q) ends the
    program, F3 opens another video.
