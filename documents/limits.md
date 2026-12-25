# What it doesn't do

## What it hasn't got

- Printers, modems and light pens.
- A second POKEY, or more memory than a 130XE's.
- Disks that are copy protected (`.atx`), and drives with their own fast ways of sending.
- Every kind of cartridge : it knows plain ones, OSS's, Williams's, the XEGS's and Atarimax's.
- Tapes with odd signals (parts of a `.cas` file called `fsk ` or `pwms`), which a few protected ones have.
- The 5200.

## What differs

- ANTIC reads a whole line when it starts. A change to the screen's memory in the middle of a line is seen in the next.
- The colours are worked out, not measured.

## Speed, on the board

Eight games, and BASIC, all keep to 60 frames a second, with every frame drawn. The machine takes 49 to 63% of core 0 (`validation.md` has each). PAL keeps to 50. In turbo, BASIC is about six times quicker, and International Karate's 6502 twice. A tape loads quickly there too.
