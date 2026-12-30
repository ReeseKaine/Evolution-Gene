EVOLUTION GENE (Linux version)   version 0.2.0
==============================
A PC port of Space Invaders Infinity Gene.

This is a PC version of the game, rebuilt from the Xbox 360 release.
It does NOT include the game's pictures, sounds or music: it uses the
files from your own copy of the game (the Xbox 360 version).

This is an unofficial fan project. It is not made by, or connected to,
TAITO or Square Enix.

Made with A.I.: much of this program's code was written with the help of A.I.
(Claude, by Anthropic), directed and play-tested by the author.


0. WHAT YOU NEED
----------------
A 64-bit (x86-64) Linux from about 2024 on: glibc 2.38 or newer (Ubuntu
24.04, Fedora 39, Debian 13, current Arch, SteamOS 3.6 and newer), with
X11 or Wayland, and PulseAudio, PipeWire or ALSA for sound. Nothing
needs installing: the libraries it uses (SDL3, FFmpeg) are in this
folder.


1. SETTING UP
-------------
Start evolution-gene: double-click it in your file manager, or in a
terminal, in this folder:

    ./evolution-gene

The first time, a setup screen opens. It looks for your copy of the game
by itself: next to evolution-gene (and in the folders inside it), in
Downloads and on the Desktop. If it finds the game, click "Install from
the game found". If not, show it where the game is:

  - "Choose the game's file (or .zip)..."
                        pick the game's package file, or a .zip that
                        holds it. On an Xbox 360 drive the package is
                        the big file (about 180 MB) in
                        Content/0000000000000000/58410A4D/000D0000/
  - "Choose a folder to search..."
                        pick a folder and Evolution Gene searches it for
                        the package (for example the folder you
                        copied the game to from your console).
  - Or drag the file or folder onto the setup window.

(The two "Choose" buttons use your desktop's file picker. If nothing
opens, drag the file onto the window instead, or put it in this folder.)

The setup screen works with the mouse, the keyboard (arrow keys and
Enter) or a controller (d-pad and A). Tip: put the game's package (or
its .zip) in the Evolution-Gene folder before the first start, and it
is found straight away.

Evolution Gene then copies the game's files (about 170 MB) into a
"Media" folder next to evolution-gene. This takes under a minute and is
only done once. (If that folder can't be written to, they go to
~/.local/share/Evolution Gene/Media.)

Already have the Media folder? Put it next to evolution-gene and the
setup is skipped:

    Evolution-Gene/
        evolution-gene
        Media/
        (the lib*.so files)

The game starts in fullscreen (borderless, at your desktop's size).
Alt+F4 or the menu's QUIT closes it.


2. CONTROLS
-----------
An Xbox-style controller works best (plug it in before starting).

Keyboard:
    Arrow keys      move
    Z or Space      fire / OK          (the A button)
    X               back               (the B button)
    C / V           the X / Y buttons
    A / S           the shoulder buttons
    Q / W           the triggers
    Enter           pause              (Start)
    Escape          the Back button


3. MUSIC MODE
-------------
Music Mode builds stages from your own songs. Put music files in your
"Music" folder (~/Music), or in a folder named "music" next to the game:

    Evolution-Gene/
        music/          <- your songs (MP3, OGG, FLAC, WAV, M4A...)

Subfolders work too. In the song list, stay on a song for a second to
hear it, and press A (Z) to play its stage.


4. YOUR SAVE
------------
Settings and progress are saved automatically in:

    ~/.local/share/Evolution Gene/gamedata.bin

To start over, use HELP & OPTIONS > SETTINGS > INITIALIZE, or delete that
file.


5. OTHER
--------
Optional start options (after the program name, e.g.
./evolution-gene --window):
    --window        play in a window instead of fullscreen
    --4k            draw at 3840 x 2160
    --data FOLDER   use a Media folder somewhere else

The licenses of the libraries used (SDL3, FFmpeg) are in the "licenses"
folder.


6. VERSION HISTORY
------------------
0.2.0 (2026-12-30):
  - Stage 3-1 "Gene Duplication": the game no longer quits when the boss
    arrives (the bosses' pictures could not be found).
  - Music: the title's jingle plays (and repeats) on its own, no longer
    over a stage's music, and the jingle after a boss plays once, not
    twice.
  - Stage 3-4: the boss no longer climbs off the top of the screen. The
    screen's scrolling now carries enemies along as in the original,
    and the stage's solid blocks stop your ship and shots again.

0.1.0 (2026-12-29): the first release.
