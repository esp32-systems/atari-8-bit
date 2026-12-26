# Programs that were tried

From the archive that the owner supplied. None is in the repository. All on 25th December 2026, on the PC but for those under "On the board", as an NTSC 130XE without BASIC unless it says otherwise. The pictures were looked at. The sound wasn't listened to.

## Played

These were got into play, and answered the joystick or keys.

| Program | What it tries |
| --- | --- |
| Alley Cat, Archon, Boulder Dash, Centipede, Choplifter, Donkey Kong, Drol, Encounter!, Fort Apocalypse, Joust, Lode Runner, Miner 2049er, Montezuma's Revenge, Pac-Man, Spelunker, Star Raiders | |
| Ballblazer, The Eidolon, Rescue on Fractalus | |
| Dimension X | | WSYNC to the cycle, and colours changed in the middle of a line |
| Koronis Rift | Its own disk loader, on POKEY's serial port. It takes about 35 seconds after the title, as it would |
| Mirax Force | POKEY's timers |
| Satan's Hollow | When WSYNC ends. The picture is as MAME's |
| Spider City | Players moved in the middle of a line |
| Surf's Up | When WSYNC ends : the horizon is straight, and still |

## On the board

The owner tried these on the Olimex board, and they work : Dimension X and Ballblazer (disks), Joust (a cartridge), and the Ultima II pinball table (a `.xex` program). They said that three more are fine, of the four others below.

All eight keep to 60 frames a second, with every frame drawn. This is how much of core 0 the machine takes, over 3 seconds :

| Program | Core 0 | In version 1.0 |
| --- | --- | --- |
| BASIC | 26% | 52% |
| Ghostbusters, its title | 27% | 49% |
| Boulder Dash | 44% | 49% |
| Joust | 37% | 51% |
| Ultima II | 41% | 54% |
| Dimension X | | 54%, and its title 57% |
| Yoomp!, its title | 46% | 61% |
| Ballblazer | 34% | 62% |
| International Karate, its demonstration | | 63% |

## Started

These got to a title, a menu or a demonstration, and weren't taken further : Bruce Lee, Cosmic Balance (past where POKEY's timers can stop it), Dandy, Dropzone, Elektra Glide, Ghostbusters (as far as its first questions), International Karate, Jumpman Junior, Mail Order Monsters, Micro League Baseball, M.U.L.E. (on an 800, with four players offered), Seven Cities of Gold, Two Gun, Ultima II and III (the pinball tables of those names), Yoomp!

## Tapes

Cassette 50, both sides : all 50 of its BASIC programs load, run, and get to a title, instructions or a game. Parachute stops with an error if no key is pressed for some seconds. That is its own mistake : its colour counter goes past 255.

At real speed the first was loaded by a 130XE, as NTSC and PAL, and by an 800. A program saved at real speed loaded again. Tapes that start by themselves were tried only with one made for it.

## Doesn't start

Clonus : side A stops at an empty screen, as it does in MAME. Side B is a DOS disk, and gets to its menu.

## What isn't tried

- Protected disks (`.atx`) : there are none in the archive, and they can't be read.
- Four joysticks at once.

## Version 1.1

DOS 2.0S saves to an empty disk from the menu, and lists it. BASIC saves to an empty tape. 48 disks and programs end with the same picture as in version 1.0.1, with and without artifact colours.
