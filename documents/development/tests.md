# The tests

All run on the PC. None needs the board, or ROMs. GitHub runs them all, each time.

| | Against | How long | |
| --- | --- | --- | --- |
| `make -C source/shared/parts/6502/test test` | Tests for each opcode | Under a minute | The 6502. It downloads them the first time |
| `make -C source/shared/parts/antic/test test` | Worked out | Seconds | Lines, cycles, scrolling, what is drawn |
| `make -C source/shared/parts/gtia/test test` | Worked out | Seconds | Colours, players, priorities, collisions, changes in a line |
| `make -C source/shared/parts/pokey/test test` | Worked out | Seconds | Timers, noises, the serial port, the keyboard, frequencies |
| `make -C source/components/pia/test test` | Worked out | Seconds | Ports, control lines, interrupts |
| `make -C source/components/tape/test test` | Worked out | Seconds | Bytes, times, the signal, odd files |

The first can fail on GitHub because the server that its tests are from is busy (503). Run it again.

Not scripts, but done by hand : starting many programs and looking at the pictures (`../validation.md`), and comparing a few with MAME.

A run that ends by itself, and leaves a picture to look at :

```
build/atari8 -headless -speed 0 -frames 1300 -type 'PRINT 6*7\n' -screenshot out.ppm
```
