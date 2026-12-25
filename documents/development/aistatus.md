# Where it has got to

For whoever picks this up. Read it first, then `plans.md`.

**It works on the PC, and builds for the board. It has never been on the board.** It is an Atari 130XE, or a 65XE, 800XL, 600XL, 1200XL, 800, 400 or XEGS. All of them start. Sixteen games start from disks and cartridges, as far as their titles or demonstrations. None has been played yet, and it hasn't been compared with MAME.

## The rules

- `/aux/systems/common/reference.md` is how everything is done here.
- **The board isn't yours.** The owner has to say, and `/aux/systems/board.md` says who has it.
- **Never commit ROMs or games.** They are in `build/` and `disks/`, which git ignores. Run `python3 /aux/systems/common/audit.py atari-8-bit` before any push.
- It is https://github.com/esp32-systems/atari-8-bit, which is private. Pushing is routine. `github.md` has its builds.

## Traps

- Don't run two builds in this directory at once : they write over each other.
- `7z` can't read some of the owner's archive. `unrar` can.
