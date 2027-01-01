# The picture : `shared/parts/antic` and `shared/parts/gtia`

**ANTIC does a whole line at its start.** It reads the display list, players, screen and characters, and leaves a line of colour clocks, each a playfield number. It also lists the cycles that this took, which are the 6502's loss.

- So a change to the screen's memory in the middle of a line is seen in the next. No program that was tried minds.
- Refreshing the memory waits for a free cycle. If the next is due by then, it is lost. In a line of text there is room for only one.
- The bytes of a line are kept, as most modes use them for more than one.

**The GTIA draws as the line goes.** Before the 6502 touches one of its registers, `GTIRun` draws up to there. So colours and players can change in the middle of a line.

- A player starts when the line gets to where it is, then goes on by itself. So one that is moved can be seen twice.
- Priorities are the logic that Atari published, so clashes come out black or mixed, as they should.
- `seen` notes each mix of players and missiles that was drawn, and over what. The collision registers are worked out from it when they are read.
- `_DrawArtifacts` is for the colours that an NTSC television makes of high resolution. A dot alone has a colour, and two together are white.
