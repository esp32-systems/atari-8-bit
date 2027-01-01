# Using it

It is an Atari 130XE, or a 65XE, 800XL, 600XL, 1200XL, 800, 400 or XEGS. It needs ROMs : see `roms.md`.

## On a PC

```
make -C source/atari8 emulator
build/atari8 -nobasic -load game.atr
```

It needs a C compiler, CMake and SDL3. `build/atari8 --help` lists the options.

| | |
| --- | --- |
| `<file>` | Start this file, from anywhere on the PC. It can be before or after the options |
| `-start <file>` | Start one that is on the storage |
| `-model <name>` | `130xe` (as it is without this), `65xe`, `800xl`, `600xl`, `1200xl`, `800`, `400`, `xegs` |
| `-pal` `-ntsc` | Which television. It is NTSC without either |
| `-basic` `-nobasic` | With BASIC, or not. On an XEGS, not is without its keyboard, so it starts Missile Command |
| `-load <file>` | A disk, program, cartridge or tape from the PC. It starts it |
| `-program <path>` | A program or cartridge on the storage |
| `-tape <path>` | A tape on the storage. If it isn't there, it is an empty one, to save on |
| `-a` `-b` `-c` `-d` `<path>` | A disk on the storage, in drive 1 to 4 |
| `-artifacts` `-artifacts2` | The colours that an NTSC television makes of high resolution, which Choplifter, Drol and others are drawn for. The second has them the other way round |
| `-realdisk` | Disks and tapes at their real speed. If not, everything goes flat out while a tape is read. A disk game with a loader of its own always goes at the real speed |
| `-turbo` | The 6502 as fast as it will go |
| `-speed <n>` | Times real speed, 1 to 16. 0 is flat out |
| `-type <text>` | Type it when BASIC is ready. `\n` is RETURN |
| `-frames <n>` `-screenshot <file>` `-dump <file>` | Run for so long, then save the picture, or the memory |
| `-storage <dir>` `-headless` `-control [port]` `-debug` | Where the "SD card" is, no window, `control.py`, and start in the debugger |

## Keys

| | | | |
| --- | --- | --- | --- |
| F2 | OPTION | Ctrl-F11 | The menu |
| F3 | SELECT | Scroll Lock | The debugger |
| F4 | START | Ctrl-F12 | Turbo |
| F5 | RESET | Ctrl-Escape | Restart |
| F6 | HELP | Home | Clear the screen |
| F7, Pause | BREAK | ` | The inverse video key |

Gamepads are the joysticks. The number pad is the first one too : 8, 2, 4 and 6, with 0 or the right Alt to fire.

## The debugger

| | |
| --- | --- |
| Scroll Lock | Stop, and run again |
| F5, Escape | Run |
| F7, F8 | One instruction, or over a call |
| F9 | A breakpoint at the top line, or none |
| F2 | Back to where it is |
| F1 | Restart |
| F3, then F4 and F6 | The memory is a page of the RAM, and the one before or after |
| 0-9, A-F | The code's address. With Shift, the memory's |
| Up, Down | The memory, a screenful back or on |
| Tab, held | The picture |

## The menu

It chooses the model, the television, artifact colours, BASIC, the disks, the tape, and the program or cartridge. Most are used from the next restart. What you choose is kept in `atari8.cfg`, which on the board is in `/software/atari-8-bit` on the SD card.

## Files

| | |
| --- | --- |
| `.atr` `.xfd` | Disks. What is written to them is saved, a second after the last of it. "(make an empty one here)" in the menu makes one, ready for DOS 2 to save to |
| `.cas` | Tapes. "(make an empty one here)" makes one to save on. "Restart, and load it" in the menu does the rest : it all goes flat out while the tape is being read. The real computer reads it, so it takes as long as the CPU needs for that. A tape that starts by itself is started without BASIC. CSAVE and the like go on the end of it |
| `.xex` `.com` | Programs. They are loaded without DOS |
| `.car` `.rom` `.bin` | Cartridges. Without a `.car` header, only 8K and 16K ones |

## Controlling it from the PC

`source/scripts/control.py` controls the emulator from a PC while it runs : the board, over its USB-C cable, or with `-r` the PC version, if that was started with `-control`. In the Windows and Linux downloads it is beside the emulator, as `control.py`, and needs Python 3. It copies files, starts programs, presses keys, takes pictures, reads and changes memory, and measures the speed. [control.md](control.md) has all its commands, as `-h` does.

```
control.py shot   save the display, as shot.png
```

## The launcher

On a board with the launcher, which keeps several systems in its flash, **Shift-Pause goes to the launcher's menu**, and so does Ctrl-Alt-AltGr with Shift. The machine is stopped at once, as when the board is reset. Without the launcher it does nothing.
