# POKEY and the PIA : `shared/parts/pokey` and `components/pia`

- `pokey.c` is the timers, serial port, keyboard, paddles and random numbers. `pokey_sound.c` is the sound, which runs on the other core from a queue of writes. They share only `POKPeriod` and the noises.
- Timers are kept as the time that each next reaches zero, so nothing has to count.
- The noises are made at the start : 131071 bits, 511, 31 and 15. RANDOM is 8 bits of the first or second, from how long ago SKCTL let it go.
- **"All sent" isn't kept.** It is an interrupt for as long as nothing is being sent. The OS and loaders depend on that.
- A sound quicker than 40 cycles is heard only as a steady level. So is "volume only", which is how speech is done.
- The PIA's CA2 is the cassette's motor, and CB2 the serial port's command line. Port B is the memory control on an XL or XE, and joysticks 3 and 4 on a 400 or 800.
