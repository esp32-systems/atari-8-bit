// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      antic_module.h
//      Purpose :   ANTIC : the display list, the screen, and the cycles that it takes from the 6502.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once
#include <stdint.h>
#include <stdbool.h>

#define ANT_CYCLES      (114)                                                       // In a line
#define ANT_CLOCKS      (228)                                                       // Colour clocks
#define ANT_FIRST_LINE  (8)                                                         // The picture's
#define ANT_LAST_LINE   (248)                                                       // and the first after it
#define ANT_NMI_CYCLE   (8)
#define ANT_SYNC_CYCLE  (105)                                                       // Where WSYNC lets the 6502 go on
#define ANT_BYTES       (48)
#define ANT_ROOM        (ANT_CLOCKS + 64)

enum { ANT_DLI = 0x80,ANT_VBI = 0x40,ANT_RESET = 0x20 };                            // NMIEN and NMIST

typedef struct {
    uint8_t dmactl,chactl,hscrol,vscrol,pmbase,chbase,nmien,nmist;
    uint16_t list,screen;                                                           // Where the display list and screen memory have got to
    uint8_t instruction;
    bool isWaiting;                                                                 // For the vertical blank, after a jump
    int row,lastRow;                                                                // In this mode line
    bool isNew;                                                                     // The next line starts one.
    bool wasVertical;                                                               // The last one had vertical scrolling
    int lines;                                                                      // 262 or 312
    int line;
    const uint8_t *const *pages;                                                    // The memory as it sees it
    uint8_t bytes[ANT_BYTES + 8];                                                   // Of the screen, kept for the mode's other lines
    uint8_t field[ANT_ROOM];                                                        // The line, for the GTIA
    uint8_t taken[ANT_CYCLES];                                                      // The cycles it takes in this one
    uint8_t player[4],missile;                                                      // What it fetched for them
    bool hasPlayers,hasMissiles;
    uint32_t shape;                                                                 // What taken was worked out for
    uint8_t freeAt[ANT_CYCLES + 1];                                                 // Where each of the 6502's is
    int free;                                                                       // How many it has
} ANTIC;

void ANTReset(ANTIC *a,int lines);
void ANTSetMemory(ANTIC *a,const uint8_t *const *pages);                            // 256 pages. It can change
bool ANTLine(ANTIC *a,int line);                                                    // Do a line. true : there is a picture in field
bool ANTIsLastRow(const ANTIC *a);                                                  // Of its mode line, when a display list interrupt is
uint8_t ANTRead(ANTIC *a,int reg,int cycle);
void ANTWrite(ANTIC *a,int reg,uint8_t d);                                          // (WSYNC is the machine's.)
