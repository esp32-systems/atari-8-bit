// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      gtia_module.h
//      Purpose :   The GTIA : colours, players and missiles, priorities, collisions, and the console keys.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once
#include <stdint.h>
#include <stdbool.h>

#define GTI_LINE        (228)                                                       // Colour clocks in a line
#define GTI_FIRST       (32)                                                        // The first that is kept
#define GTI_CLOCKS      (192)                                                       // and how many are
#define GTI_PIXELS      (GTI_CLOCKS * 2)
#define GTI_PLAYERS     (4)
#define GTI_MARGIN      (64)                                                        // A quadruple missile or player can go this far past the end.

//
//      What ANTIC sends, for each colour clock : the background, a playfield's colour, or two pixels of high resolution.
//
enum { PF_NONE,PF_0,PF_1,PF_2,PF_3,PF_HIGH = 8 };                                   // PF_HIGH + 0 to 3

typedef struct {
    uint8_t playerAt[GTI_PLAYERS],missileAt[GTI_PLAYERS];
    uint8_t playerSize[GTI_PLAYERS],missileSize;
    uint8_t player[GTI_PLAYERS],missile;                                            // Their pictures
    uint8_t playerColour[GTI_PLAYERS],colour[5];                                    // PF0 to PF3, then the background
    uint8_t prior,vdelay,gractl,speaker;
    uint8_t consoleKeys;                                                            // 0 for each that is pressed : START, SELECT, OPTION
    uint8_t trigger[4];                                                             // 0 for pressed
    bool isPAL;
    uint8_t artifacts;                                                              // 0, or 1 or 2 : a television makes colours of high resolution's lone dots.
    uint8_t seen[256];                                                              // Each mix of players (0-3) and missiles (4-7) that has been drawn, and over which colours
    bool isBusy;                                                                    // Some of those have been
    const uint8_t *field;                                                           // This line's, from ANTIC, or NULL in the vertical blank
    int at;                                                                         // Drawn up to this colour clock
    bool hasObjects;                                                                // There is something in this :
    uint8_t objects[GTI_LINE + GTI_MARGIN] __attribute__((aligned(4)));                                         // The players and missiles in this line
    uint8_t pixels[GTI_PIXELS] __attribute__((aligned(4)));                                                  // The line, as the Atari's colours
} GTIA;

void GTIReset(GTIA *g,bool isPAL);
void GTIStartLine(GTIA *g,const uint8_t *field);                                    // GTI_LINE of them, which stay there
bool GTIIsPlain(const GTIA *g);                                                     // None of the line is drawn, and only its field and the colours will matter
void GTIRun(GTIA *g,int clock);                                                     // Draw up to a colour clock
uint8_t GTIRead(GTIA *g,int reg);                                                   // (Run it first.)
void GTIWrite(GTIA *g,int reg,uint8_t d);
void GTISetPlayer(GTIA *g,int n,uint8_t d,int line);                                // From ANTIC's DMA
void GTISetMissiles(GTIA *g,uint8_t d,int line);
