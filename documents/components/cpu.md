# The 6502 : `components/cpu6502`

The Oric's, which is the C128's, with every undocumented instruction. It passes all of SingleStepTests' (186,544 tests).

`jamLeft` is how many cycles were left when a JAM instruction stopped it. The traps are JAMs, so without this each would take up to a whole line's time.

The debugger (Scroll Lock) is the same too. It also shows the line and cycle, the display list, and what POKEY's interrupts are doing. F3 shows all the RAM, then the 130XE's banks with F6.
