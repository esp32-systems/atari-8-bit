# The plan

## What the owner asked for

All on 25th December 2026 :

- "build an atarixl800 emulator in /aux/systems/atari-8-bit using the reference. I will give you roms and games". The reference is `/aux/systems/common/reference.md`.
- "allow other models".
- "target the atari 130xe instead". So the 130XE is what it is unless told otherwise, and what is tested first.

## Decisions

- **The models are a table** : each has its memory, ROMs, and what differs. 400, 800, 1200XL, 600XL, 800XL, 65XE, **130XE** and XEGS, each as PAL or NTSC.
- The framework is from the Oric's, at its v1.0, which had it from the C128's. The 6502 is too.
- ANTIC, GTIA, POKEY and the PIA are a component each, and know nothing of the machine.
- **Disks are real serial ones** : POKEY's serial port, with a drive at the other end. A quick way, which catches the OS's own routine, comes first.
- MAME's `a130xe` is what it is compared with.

## What is reused

| | From |
| --- | --- |
| `environment`, `runtime`, `common`, `display`, `usb`, `hid`, `keyboard`, `sound`, `storage`, `roms`, `network`, `control`, the scripts, the menu and settings | `oric`, v1.0 (114fd6f) |
| `cpu6502`, with its tests and debugger | The same |

## Phases

- [ ] 1. This plan, `hardware.md`, `aistatus.md`, and a local repository
- [ ] 2. The framework, renamed. `testdisplay` runs on the PC, and builds for the board
- [ ] 3. The 6502, tested, then its speed in the real memory map on the board. *Done when it is known to take under 25% of core 0, or made quicker*
- [ ] 4. Memory, with the 130XE's banks, the PIA, POKEY's timers, and ANTIC's timing and interrupts. *Done when the ROM waits for a key*
- [ ] 5. The picture and the keyboard. *Done when a typed program runs*
- [ ] 6. Programs (`.xex`), cartridges and disks (`.atr`), the quick way
- [ ] 7. The menu and settings
- [ ] 8. The sound
- [ ] 9. Disks through the serial port, and tapes (`.cas`)
- [ ] 10. Turbo
- [ ] 11. The other models
- [ ] 12. Real programs, compared with MAME, and what that finds put right
- [ ] 13. The rest of the documents
- [ ] 14. Run it on the board

## Put off till later

| Question | What was done meanwhile |
| --- | --- |
| Where does it go on GitHub ? | It is a local repository. `esp32-systems/atari-8-bit`, private, would be like the others |
| The 130XE's own BASIC, revision C (`co24947a.rom`), hasn't been supplied | Revision B is used if it isn't there |
| The XEGS's ROM (`c101687.rom`) hasn't either | The XEGS will need it |
| When may the board be used ? | Everything is on the PC. When it may be, `/aux/systems/board.md` says how it is shared |
