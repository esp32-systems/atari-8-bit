// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      tape_module.h
//      Purpose :   A cassette : a .cas file, as the signal that comes off it.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once
#include <stdint.h>
#include <stdbool.h>

#define TAP_NEVER       (INT64_MAX / 2)

typedef struct {
    const uint8_t *file;                                                            // It isn't changed, or freed, here.
    int size;
    int clock;                                                                      // Cycles in a second
    int at;                                                                         // The block that it has got to : where its bytes are, or size at the end
    int length,gap,baud;                                                            // Its bytes, the milliseconds before it, and its speed
    int done;                                                                       // Bytes of it that have been heard
    bool isMoving;
    bool isLost;                                                                    // The byte that it is in won't be heard.
    int64_t start;                                                                  // When its first byte starts. When it isn't moving, how long until then
} TAPE;

bool TAPInsert(TAPE *t,const uint8_t *file,int size,int clock);                     // false : it isn't a tape. It is at the start, and stopped
void TAPRewind(TAPE *t);
void TAPSetMotor(TAPE *t,bool on,int64_t now);
int TAPRun(TAPE *t,int64_t now);                                                    // The next byte that has all been heard, or -1. Call it until it is
int64_t TAPNext(const TAPE *t);                                                     // When there will be another
bool TAPIsLow(const TAPE *t,int64_t now);                                           // The signal, as it is now
void TAPLoseByte(TAPE *t,int64_t now);                                              // What receives it started again in the middle of one.
bool TAPIsBetween(const TAPE *t,int64_t now);                                       // In the gap before a block
void TAPHold(TAPE *t,int64_t until);                                                // The next block doesn't start before this.
const uint8_t *TAPBlock(TAPE *t,int *length,int64_t now);                           // All of the block it is in, or next, and go past it. NULL at the end
bool TAPIsAtEnd(const TAPE *t);
int TAPPercent(const TAPE *t);
