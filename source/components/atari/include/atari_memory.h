// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      atari_memory.h
//      Purpose :   Memory, and the 6502 that uses it.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "cpu6502.h"

#define ATARI_RAM       (0x20000)                                                   // 64K, then the 130XE's other four banks
#define ATARI_TRAP      (0x0100)                                                    // A JAM is put here, for a program's loader : the bottom of the stack
#define ATARI_SIOV      (0xE459)                                                    // The OS's serial routine

typedef struct {
    uint8_t *ram;
    uint8_t portB;                                                                  // The XL's and XE's memory control
    bool hasSIOTrap;
} ATARIMEMORY;

extern ATARIMEMORY atariMemory;
extern M65STATE cpu6502;

bool MEMInitialise(void);                                                           // false if there isn't enough
void MEMReset(void);                                                                // As it is when it is turned on, for the machine there is now
void MEMSetPortB(uint8_t pins);
void MEMSetCartridge(const uint8_t *low,const uint8_t *high);                       // 8K at $8000, and at $A000. NULL for none
bool MEMHasCartridge(void);                                                         // at $A000
void MEMSetTrap(bool on);                                                           // Stop at SIOV
const uint8_t *const *MEMGetAnticPages(void);
void MEMTakeOutBASIC(void);                                                         // Its cartridge, until the next reset
uint8_t MEMPeek(uint16_t address);                                                  // As the CPU sees it, but not the chips
void MEMPoke(uint16_t address,uint8_t d);                                           // RAM, whatever is over it
void CPUReset6502(void);
int CPUExecute6502(int cycles);
