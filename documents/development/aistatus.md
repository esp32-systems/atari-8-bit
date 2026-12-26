# Where it has got to

**Version 1.1 is released**, and its own files were tried on Linux, Windows (Wine) and the board, where it keeps to full speed (26th December 2026).

For whoever picks this up. Read it first, then `plans.md`.

**It works, on the PC and on the board.** It is an Atari 130XE, or a 65XE, 800XL, 600XL, 1200XL, 800, 400 or XEGS, PAL or NTSC. It has disks, tapes, programs and cartridges. 25 games have been played, 16 more started, and 50 loaded from tape : see `../validation.md`. On the board, eight games keep to 60 frames a second, with 63% of core 0 at most.

**Version 1.0.1 is released**, and its own files were tested on Linux, Windows (Wine) and the board. What is left is in `../todo.md`.

## The rules

- `/aux/systems/common/reference.md` is how everything is done here.
- **The board isn't yours.** The owner has to say, each time, and `/aux/systems/board.md` says who has it.
- **Never commit ROMs or games.** They are in `build/` and `disks/`, which git ignores. Run `python3 /aux/systems/common/audit.py atari-8-bit` before any push.
- It is https://github.com/esp32-systems/atari-8-bit, which is public. Pushing is routine, after the audit.

## Traps

- WSYNC is to the cycle. Dimension X and Mail Order Monsters show at once if it is one out.
- MAME's Atari draws by the line, so it is no guide to what happens in the middle of one.
- A game that seems stuck may have its own loader, at a real drive's speed. Koronis Rift takes 35 seconds after its title.
- Don't run two builds in this directory at once : they write over each other.
- `7z` can't read some of the owner's archive. `unrar` can.
