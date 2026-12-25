# Sources

**No code was copied from any source in the first table** : they were read for facts, or run to compare with.

| Source | What was taken from it |
| --- | --- |
| The XL's OS, disassembled | How it reads a tape, and measures its speed |
| Koronis Rift's loader, disassembled | How a game uses the serial port itself |
| MAME 0.289 | Run, to compare pictures of six programs with. Its Atari draws by the line, so it is no guide to what happens in the middle of one |
| SingleStepTests' 6502 | Tests of each instruction. Downloaded by the test |

The rest of `hardware.md` is generally known, and was borne out by programs working.

What the ROMs are is in `../roms.md`. They are not free to publish, and aren't in the repository. Nor are the programs that it was tried with.

## Code from the owner's other projects

| | From | |
| --- | --- | --- |
| `environment`, `runtime`, `scripts`, `cpu6502`, `control`, `roms`, `display`, `usb`, `hid`, `keyboard`, `sound`, `storage`, `network`, `common`, the menu and settings | `oric`, v1.0 (`114fd6f`), which had most of it from `commodore-128` | Names changed, and the commands and menu are the Atari's |
| `atari_run.c`, `atari_video.c`, `atari_sound.c` | `oric`'s | The queues and timing |

`antic`, `gtia`, `pokey`, `pia`, `tape`, and the rest of `atari`, are new.

## Code by others

| | |
| --- | --- |
| `cpu6502` (`m65_execute.h`, `m65_state.c`) | Partly from xemu, by LGB. **GPL v2 or later**, so the whole program is GPL |
| `display/src/lt8912b.c`, `esp_lcd_lt8912b.h` | Espressif's HDMI bridge driver, Apache 2.0 |
| `common/src/font.c` | The font, from the Neo6502 firmware, MIT |
| `storage/src/usbkey.c` | By Veselin Sladkov and the owner. It has no licence notice |
| TinyUSB, ESP-IDF, esp_codec_dev | Downloaded when building |

**The licence is GPL version 3** (`LICENSE`), as the C128's is, with the parts by others in `NOTICE`.
