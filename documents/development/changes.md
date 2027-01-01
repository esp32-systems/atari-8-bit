# Changes, newest first

## 1st January 2027 : version 1.6

- **Ctrl-F11 opens the menu**, and closes it. It was Print Screen, which Windows and Linux use for a picture of the screen. Print Screen is now an ordinary key.
- **The Windows and Linux downloads have `control.py`**, which works the emulator from a script or the command line. It needs Python 3. `control.md` has its commands.
- `install.md` explains the launcher, which keeps several emulators on the board.

## 1st January 2027 : version 1.5

- **On the SD card, everything but the ROMs is in `/software/atari-8-bit`**, which was `/atari-8-bit`. Move yours, or it won't find them. That is the games, the disks, and the settings. The ROMs stay in `/systems/roms/atari-8-bit`.
- **On the PC, a file is started by its name by itself**, as the last thing on the line. `-start` is for one on the storage. `usage.md` has them.
- `control.py`'s `start` restarts the computer, so what it puts in starts.
- The parts that the emulators have in common are in one place, https://github.com/esp32-systems/components, as `source/shared`. Nothing is different to use. A `git clone` needs `--recurse-submodules`, or the first `make` fetches it.

## 29th December 2026 : version 1.4

- **On the SD card, the ROMs go in `/systems/roms/atari-8-bit`**, which were in `/roms`. **Everything else is in `/atari-8-bit`**, which was `/atari8`. Move yours, or it won't find them.
- **A quick tap of Scroll Lock always stops it for the debugger**, and quick taps of the debugger's own keys work too. One that was let go before the debugger looked was missed.
- **The menu's lists start in `/atari-8-bit`**, if it is there and nothing has been chosen yet, and not at the top of the card.
- **The lists of files show everything.** What can't be used here is grey, after the rest.

## 28th December 2026 : version 1.3

- **Shift-Pause goes to the launcher's menu**, and so does Ctrl-Alt-AltGr with Shift, on a board that has the launcher.
- **`control.py` is the same in every one of these emulators.** What is only for this one is in `machine.py`, beside it. All the commands are in `documents/control.md`. Some have changed : `run` takes its frames in decimal. It can `try` a file from the PC, and `shot` takes PNG or PPM.
- **The debugger's keys are the same in every one of these emulators.** Up and Down move its memory, and Escape runs it. They are all in `documents/usage.md`.
- **The debugger's cycles are those since the frame began**, in decimal.

## 26th December 2026 : version 1.2

- **The board's green LED flashes while something loads.**
- **Tapes load quicker** : everything goes flat out while one is being read. "Disks and tapes" in the menu has the real speed too.
- **More tapes load.** The Atari's own OS reads them now, and no part is skipped : Boulder Dash needs that. One that starts by itself has BASIC left out, as if OPTION was held : Zeppelin and Fort Apocalypse need that.
- What is saved with `LIST"C:"` can be read again. All but its first part was lost, unless the tape was at its real speed.
- **In a list of files, a letter goes to the first name that starts with it**, and again to the next.

## 26th December 2026

- **Version 1.1.**
- Empty disks, for DOS 2, and tapes can be made from the menu.
- The machine takes far less of the board : 26% of core 0 in BASIC, where it was 52%.

## 25th December 2026

- **Version 1.0.1.**
- Only the ROMs of the model that is chosen have to be there. Version 1.0 always wanted the XL's.
- **Version 1.0.**
- Tests for ANTIC, the GTIA, POKEY, the PIA and the cassette.
- Tapes, quickly or as they did, and saving to them.
- Run on the board for the first time : full speed, and nothing had to be changed.
- The colours that an NTSC television makes of high resolution.
- WSYNC is to the cycle, which Dimension X and Mail Order Monsters need.
- The first version. Eight models, disks, programs, cartridges, sound, joysticks, the menu, debugger and `control.py`.
