# The ROMs

They are copyright, and aren't here.

**`/systems/roms/atari-8-bit/` on the SD card**, each as a file of its own, with the name it has below.

- They can be sent to a board that is running, even one that is waiting for them : `python3 source/scripts/control.py roms`. One that is already running a machine must be restarted to use new ones.
- **On the PC** the "SD card" is the `-storage` directory, so it is `systems/roms/atari-8-bit/` in that. If they aren't there, `build/roms/atari-8-bit/`, beside the program, is looked in.

**Only the ones of the model you use are needed.** If the model that is chosen hasn't got its ROMs, it starts as the first that has. The menu leaves out the others, and says which files they need.

| Model | It can't start without |
| --- | --- |
| 130XE, 65XE, 800XL | `co61598b.rom` |
| 600XL | `co62024.rom`, or `co61598b.rom` |
| XEGS | `c101687.rom`, or `co61598b.rom` |
| 1200XL | `co60616b.rom` and `co60617b.rom` |
| 800, 400 | `co12399b.rom`, and a pair : `co12499b.rom` and `co14599b.rom`, or the two of revision A, or PAL's |

BASIC is never needed to start.

| File | Bytes | What it is | SHA-256 |
| --- | --- | --- | --- |
| `co61598b.rom` | 16384 | The OS of the 65XE, 130XE and later 800XLs. | `a77050b2d81db2d11eaa3dbafd8ec2531b478abcc3bcc4b0d846b634e885edb1` |
| `co24947a.rom` | 8192 | BASIC, revision C. The 130XE's. It is also in the XEGS's ROM, and used from there if this isn't here | `4988cb41121921f997ab17a59dd1909fece9273699eba0c6fbaafae104aa27b0` |
| `co60302a.rom` | 8192 | BASIC, revision B. The 800XL's | `43de6502b77d3e7058fce6f4ed261cafbec37926b797bb1ae24470d39c998ea9` |
| `basica.rom` | 8192 | BASIC, revision A. The 400's and 800's | `0ace07d4ed099d700d63b3220a7f6bcfc5e2627975b2b0bb3157796bb12852da` |
| `co12399b.rom` | 2048 | 400 and 800 : arithmetic | `b1f7774bad07e02e03ef53ece3c29a5b7546fe967a42a73d0a4f65ce6248bde7` |
| `co12499b.rom` | 4096 | 400 and 800 : the OS, revision B, first half | `7bb438a6f6f1d113acf314a9726aec4115869a87a22c0b03a472d4f71f1e5892` |
| `co14599b.rom` | 4096 | and second | `dbc3e97f9e9bbfd7632895f29584f0137aea4dc95f2430f04c8060fff5a6ca3b` |
| `co12499a.rom` | 4096 | The same, revision A | `80b099ebb99b3d2c1603dfc891d2362fa716e6b3bd095a278dfba3e506584608` |
| `co14599a.rom` | 4096 |  | `3926493cb27f3e9489d77d380a9c2fd63c14564b3b3daa89268555bdda2ad61e` |
| `co15199.rom` | 4096 | The same, for PAL | `8cdf0168b075d56d8c60cae949b23a58c7f5986f193fd4707606ed4fe9606fb5` |
| `co15299.rom` | 4096 |  | `9531b77a051bc3abcfab49728c6efd03b8d645008a1457e58d6179467b1a9648` |
| `co60616b.rom` | 8192 | The 1200XL's OS, first half | `d1eb0dcda7445e18709b7f63cb716cb2562323a4906a32af9e1158fb25375452` |
| `co60617b.rom` | 8192 | and second | `922c76fe56faf81c872d18ff2d8939e47f9335f37aa95fb37ba8f47e7986d5bc` |
| `co62024.rom` | 16384 | The 600XL's OS. Without it, the first in this list is used | (Not supplied yet, so not worked out) |
| `c101687.rom` | 32768 | The XEGS's OS, BASIC, and Missile Command | `1861b6265e14a2293a8f80b2fe05e536b61bf96b315266364e0818148932e811` |

The names are MAME's, but for `basica.rom`. The sums are of the files that the owner supplied, on 25th December 2026. MAME lists them with the same CRC-32s, but marks the 400's, 800's and 1200XL's as not known to be good.

If you have them in a zip file or a directory, whatever they are called, this finds them by their sums and puts them in `build/roms/atari-8-bit` :

```
python3 source/scripts/getroms.py <zip file or directory>
```

There is no official place to download them. They can be read from a machine's own chips.
