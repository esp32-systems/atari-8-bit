# The machine : `components/atari`

- **The models are a table**, in `atari_machine.c` : how much memory, whether it is an XL or XE, has BASIC in it, and has the 130XE's banks. The rest of the code asks the table.
- `atari_memory.c` has a pointer for each page of 256 bytes : one table for reading, one for writing, one for fetching instructions, and one for ANTIC, which can see another bank. $D0 to $D7 have none, as those are the chips. The 6502 is built into this file.
- **A trap is a JAM in a copy of its page that only instruction fetches see.** So a program that reads the OS's ROM, to check it, finds nothing odd. `$E459` (SIOV) has one, for quick disks and tapes, and `$0100` has one, for loading programs.
- **Time is in the machine's cycles.** At the start of a line, ANTIC says which of its 114 cycles it takes. The 6502 is counted in its own cycles, and `_CycleOf` turns one into the other. `_RunTo` runs it up to the next time that anything could happen. After a write to a chip it stops, and that is worked out again.
- **WSYNC is to the cycle.** The 6502 does one more cycle after writing to it, then stops until 105. If the write was too late, that is 105 in the next line. Dimension X and Mail Order Monsters show at once if it is one out.
- In turbo the 6502 has `rate` cycles for each of its own. Everything else is as it was. `rate` goes up slowly while there is time to spare, and straight down when there isn't.
- `atari_program.c` loads `.xex` files in the 6502's own time : it puts a part in memory, then calls its INIT, which comes back to the trap at `$0100`. It is started by the OS's own attempt to read a disk.
- `atari_keyboard.c` has the keys' codes. OPTION is held for 90 frames after a restart when BASIC is off, as that is how an XL is told.
- `atari_video.c` queues lines for core 1, which draws them three times the size. A line that hasn't changed isn't drawn, or even made : `_Picture()` compares a checksum of what ANTIC sent and the colours. If there are players in it, or it was changed on its way, it compares the pixels.
- `atari_sound.c` queues writes to POKEY for core 1, with their times.
