# The machine

Facts about the real one that the code depends on. They are generally known, and programs that depend on them work. The cycles, lines, timers and noises are what the tests check too (`tests.md`).

## Time

| | NTSC | PAL |
| --- | --- | --- |
| The clock | 1.789773MHz | 1.773447MHz |
| Cycles in a line | 114 | 114 |
| Lines in a frame | 262 | 312 |
| Frames a second | 59.92 | 49.86 |

- A cycle is two colour clocks, and a colour clock is two high resolution pixels.
- The picture is lines 8 to 247. The vertical blank's NMI is in line 248, and a display list interrupt in the last line of its mode, both at cycle 8.
- **ANTIC takes cycles from the 6502** : 9 a line to refresh the memory, and one for each byte of the display list, players, missiles, the screen and characters.
- Writing to WSYNC stops the 6502 until cycle 105, after one more cycle. Dimension X's loop depends on that one.

## Addresses

| | |
| --- | --- |
| $D000-$D0FF | GTIA, every 32 |
| $D200-$D2FF | POKEY, every 16 |
| $D300-$D3FF | The PIA, every 4 |
| $D400-$D4FF | ANTIC, every 16 |
| $D500-$D5FF | For cartridges : any access can change their banks |
| $D800-$DFFF | The floating point part of the OS |

## The PIA's port B, on the XL and XE

| Bit | |
| --- | --- |
| 0 | 1 : the OS is at $C000-$CFFF and $D800-$FFFF. 0 : RAM |
| 1 | 0 : BASIC is at $A000-$BFFF |
| 2, 3 | (130XE) Which 16K bank is at $4000-$7FFF |
| 4 | (130XE) 0 : the 6502 sees the bank |
| 5 | (130XE) 0 : ANTIC does |
| 7 | 0 : the self test, from $D000 in the OS's ROM, is at $5000-$57FF, if the OS is there |

On a 400 or 800, port B is joysticks 3 and 4.
