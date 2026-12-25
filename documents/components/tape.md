# The cassette : `components/tape`, and `atari_tape.c`

**`tape` is a `.cas` file as a signal.** It knows only of time : when each byte has been heard, and if the signal is high or low now. `atari_tape.c` joins it to the motor and to POKEY.

- **The OS measures a tape's speed itself**, from the two $55s that start each block : it reads the signal through SKSTAT, and times 19 changes. Then it writes 0 to SKCTL, so the byte that it is in the middle of is never received. `TAPLoseByte` is that. Without it, everything after is a byte out.
- **Quick** : SIOV's trap gives the OS a whole block. The wait of about 20 seconds at the start is the OS's own, and is still there.
- In the quick way, a block waits in its gap until something listens : the receive interrupt is on, or SKSTAT is read 8 times in a frame. (The OS's keyboard reads it once.)
- **What is recorded goes at the end**, whatever the tape was at, so nothing is lost by mistake. The file is written a second later.
- `TPEStart` starts a tape as people did : START held for one that starts by itself, then RETURN at the beep. For BASIC, CLOAD is typed, then RUN when the motor has stopped.
- Blocks of odd signals (`fsk `, `pwms`) are skipped.
