# Where it has got to

For whoever picks this up. Read it first, then `plans.md`.

**It works on the PC, and on the board**, where eight games keep to 60 frames a second, with 63% of core 0 at most. It is an Atari 130XE, or a 65XE, 800XL, 600XL, 1200XL, 800, 400 or XEGS. All of them start. 25 games have been played, and 16 more started : see `../validation.md`. Nobody has listened to it.

## The rules

- `/aux/systems/common/reference.md` is how everything is done here.
- **The board isn't yours.** The owner has to say, and `/aux/systems/board.md` says who has it.
- **Never commit ROMs or games.** They are in `build/` and `disks/`, which git ignores. Run `python3 /aux/systems/common/audit.py atari-8-bit` before any push.
- It is https://github.com/esp32-systems/atari-8-bit, which is private. Pushing is routine. `github.md` has its builds.

## Traps

- WSYNC is to the cycle. Dimension X and Mail Order Monsters show at once if it is one out.
- MAME's Atari draws by the line, so it is no guide to what happens in the middle of one.
- Don't run two builds in this directory at once : they write over each other.
- `7z` can't read some of the owner's archive. `unrar` can.
