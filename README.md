# Evolution Gene

An unofficial PC port (Windows and Linux) of Space Invaders Infinity Gene, rebuilt in C++ with SDL3
from the hand decompilation in [space-invaders-ig-decomp](https://github.com/ReeseKaine/space-invaders-ig-decomp).

It does **not** include the game. On its first start it asks for your own Xbox 360 copy (the game's
package, a .zip holding it, or a folder to search) and copies the game's `Media`
folder out of it. No keys are needed: that part of the package isn't encrypted.

## Playing

Download a release (Windows: `Evolution-Gene-v<version>-Windows.zip`, Linux: `Evolution-Gene-v<version>-Linux.tar.gz`),
start `Evolution-Gene.exe` (Linux: `./evolution-gene`) and pick your copy of the game.
The release's README.txt covers the controls, Music Mode (your own music files) and the save file.

## Made with A.I.

Much of this project's code was written with the help of A.I. (Claude, by Anthropic),
directed and play-tested by the author.

## Disclaimer

An unofficial fan project, not made by or connected to TAITO or Square Enix. You need your own
legal copy of the game. The port uses gameplay values (hit boxes, stage lists, enemy paths) from
the original program so it plays the same. If you are a rights holder and want something changed
or taken down, please open an issue.

## Building

- `third_party/`: SDL3 and FFmpeg (avformat, avcodec, swresample, avutil; LGPL 2.1) for your system
  (`tools/build_ffmpeg.sh`), and zlib for the Windows build.
- The data tables in `src/game/shot_tables.h` and `hit_tables.h` come from the game's own program,
  so they are not in this repository. Make them from your own copy's unpacked `default.exe`:
  `python3 tools/hit_tables.py default.exe src/game/hit_tables.h` and
  `python3 tools/shot_tables.py default.exe src/game/shot_tables.h`.
- `make` (Linux) or `make -f Makefile.win` (Windows, with MinGW).
