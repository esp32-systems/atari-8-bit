# Disks : `components/atari/src/atari_disk.c`

There are two ways in, and both use the same drive.

- **Quick** : the OS's routine, SIOV, has a trap. The sector is put in memory, and it returns at once.
- **Real** : the drive is at the other end of POKEY's serial port. It hears a command of five bytes while the command line is low, says ACK, then COMPLETE, the data, and its sum, at 19200. Programs with loaders of their own always use this, so they take as long as they did (Koronis Rift).

A disk is in memory while it is in. What is written is saved a second after the last of it, and at a restart. `.atr` files say how big their sectors are, and `.xfd` files are known by their size. The first three sectors are always 128 bytes.

The commands are read, write, status, format, and the two for how a disk is laid out. A drive's own programs, and its faster ways, aren't here.
