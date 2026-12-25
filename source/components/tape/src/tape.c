// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      tape.c
//      Purpose :   A cassette : a .cas file, as the signal that comes off it.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      A .cas file is in parts. "FUJI" has a description, "baud" the speed of what follows, and "data" a block of bytes, with the
//      silence before it. There are others, for odd signals ("fsk ", "pwms" and so on) : they are skipped.
//
//      It knows nothing of the machine. Time is in cycles of its clock.
//

#include <string.h>
#include "common_module.h"
#include "tape_module.h"

#define HEADER          (8)                                                         // Of each part : a name, a length, and a number
#define BITS            (10)                                                        // In a byte, with its start and stop
#define BAUD            (600)

/**
 * @brief      Go to the next block of bytes, from the start of a part of the file. The other sorts of part are skipped.
 */
static void _Find(TAPE *t,int from) {
    t->isLost = false;t->done = 0;t->length = t->gap = 0;t->at = t->size;
    while (from + HEADER <= t->size) {
        const uint8_t *p = t->file + from;
        const int length = p[4] | (p[5] << 8),number = p[6] | (p[7] << 8);
        from += HEADER;
        if (memcmp(p,"baud",4) == 0 && number != 0) t->baud = number;
        if (memcmp(p,"data",4) == 0 && length > 0) {
            t->at = from;t->length = (from + length > t->size) ? t->size - from : length;t->gap = number;
            return;
        }
        from += length;
    }
}

static int64_t _Bits(const TAPE *t,int64_t n) { return n * t->clock / t->baud; }
static int64_t _Gap(const TAPE *t) { return (int64_t)t->gap * t->clock / 1000; }

bool TAPInsert(TAPE *t,const uint8_t *file,int size,int clock) {
    memset(t,0,sizeof(*t));
    if (size < HEADER || memcmp(file,"FUJI",4) != 0) return false;
    t->file = file;t->size = size;t->clock = clock;
    TAPRewind(t);
    return true;
}

void TAPRewind(TAPE *t) {
    t->baud = BAUD;t->isMoving = false;
    _Find(t,0);
    t->start = _Gap(t);
}

void TAPSetMotor(TAPE *t,bool on,int64_t now) {
    if (on == t->isMoving) return;
    t->isMoving = on;
    t->start += on ? now : -now;
}

bool TAPIsAtEnd(const TAPE *t) { return t->at >= t->size; }
int TAPPercent(const TAPE *t) { return (t->size == 0) ? 0 : (int)((int64_t)(TAPIsAtEnd(t) ? t->size : t->at + t->done) * 100 / t->size); }

int64_t KEEPINRAM(TAPNext)(const TAPE *t) {
    return (!t->isMoving || TAPIsAtEnd(t)) ? TAP_NEVER : t->start + _Bits(t,(t->done + 1) * BITS);
}

int KEEPINRAM(TAPRun)(TAPE *t,int64_t now) {
    int64_t end;
    while ((end = TAPNext(t)) <= now) {
        const uint8_t d = t->file[t->at + t->done++];
        const bool isLost = t->isLost;
        t->isLost = false;
        if (t->done == t->length) { _Find(t,t->at + t->length);t->start = end + _Gap(t); }
        if (!isLost) return d;
    }
    return -1;
}

void TAPLoseByte(TAPE *t,int64_t now) { if (t->isMoving && !TAPIsAtEnd(t) && now >= t->start + _Bits(t,t->done * BITS)) t->isLost = true; }
bool TAPIsBetween(const TAPE *t,int64_t now) { return t->isMoving && !TAPIsAtEnd(t) && t->done == 0 && now < t->start; }
void TAPHold(TAPE *t,int64_t until) { if (t->start < until) t->start = until; }

/**
 * @brief      High is a 1, and is what is between bytes. A byte is a 0, its bits from the lowest, then a 1.
 */
bool TAPIsLow(const TAPE *t,int64_t now) {
    if (!t->isMoving || TAPIsAtEnd(t) || now < t->start) return false;
    const int64_t bit = (now - t->start) * t->baud / t->clock;
    const int byte = bit / BITS,n = bit % BITS;
    if (byte >= t->length || n == BITS - 1) return false;
    return n == 0 || !((t->file[t->at + byte] >> (n - 1)) & 1);
}

const uint8_t *TAPBlock(TAPE *t,int *length,int64_t now) {
    if (TAPIsAtEnd(t)) return NULL;
    const uint8_t *block = t->file + t->at;
    *length = t->length;
    _Find(t,t->at + t->length);
    t->start = _Gap(t) + (t->isMoving ? now : 0);
    return block;
}
