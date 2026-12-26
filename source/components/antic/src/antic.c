// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      antic.c
//      Purpose :   ANTIC : the display list, the screen, and the cycles that it takes from the 6502.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      A line is done all at once, when it starts : the display list, the screen, and the characters' shapes are read, and
//      drawn as a byte for each colour clock, which is what the GTIA is given (see gtia_module.h). A change that a program
//      makes to the screen's memory or to ANTIC in the middle of a line is seen from the next.
//
//      It also says which of the line's 114 cycles it takes, so the 6502 has the others. They are only worked out again
//      when the line isn't like the last one.
//
//      After a jump with bit 6, it waits for the vertical blank, and its lines are empty until then.
//

#include <string.h>
#include "common_module.h"
#include "antic_module.h"
#include "gtia_module.h"

#define LIST_ON         (0x20)                                                      // DMACTL
#define ONE_LINE        (0x10)
#define PLAYERS_ON      (0x08)
#define MISSILES_ON     (0x04)
#define WIDTH           (0x03)

#define INTERRUPT       (0x80)                                                      // An instruction
#define LOAD_SCREEN     (0x40)
#define VERTICAL        (0x20)
#define HORIZONTAL      (0x10)
#define JUMP            (1)

#define BLANK_INVERSE   (0x01)                                                      // CHACTL
#define INVERT          (0x02)
#define UPSIDE_DOWN     (0x04)

#define COUNT_CYCLE     (111)                                                       // VCOUNT changes here.
#define REFRESHES       (9)
#define REFRESH_AT      (25)
#define REFRESH_LAST    (106)

//
//      What each mode is. Every is the cycles between its bytes, for a normal width of 80.
//
typedef enum { DRAW_NONE,DRAW_TEXT,DRAW_COLOUR_TEXT,DRAW_BIG_TEXT,DRAW_FOUR,DRAW_TWO,DRAW_HIGH } DRAWS;
static const struct { uint8_t rows,every;DRAWS how;uint8_t clocks; } modes[16] = {  // clocks : how wide a pixel is
    { 0 },{ 0 },
    { 8,2,DRAW_TEXT },{ 10,2,DRAW_TEXT },{ 8,2,DRAW_COLOUR_TEXT },{ 16,2,DRAW_COLOUR_TEXT },
    { 8,4,DRAW_BIG_TEXT },{ 16,4,DRAW_BIG_TEXT },
    { 8,8,DRAW_FOUR,4 },{ 4,8,DRAW_TWO,2 },{ 4,4,DRAW_FOUR,2 },{ 2,4,DRAW_TWO,1 },{ 1,4,DRAW_TWO,1 },
    { 2,2,DRAW_FOUR,1 },{ 1,2,DRAW_FOUR,1 },{ 1,2,DRAW_HIGH }
};

//
//      A byte of the screen as four colour clocks, for each way it can be. Two are for the colour text, where bit 7 of
//      the character makes colour 3 PF3 instead of PF2.
//
#define KNOWN           (16)                                                        // Kinds of line whose cycles are remembered

typedef union { uint8_t clock[4];uint32_t all; } FOUR;
static FOUR fourColours[2][256],high[256],twoColours[16];

static void _MakeTables(void) {
    static bool isDone = false;
    if (isDone) return;
    isDone = true;
    for (int d = 0;d < 256;d++)
        for (int i = 0;i < 4;i++) {
            const int pair = (d >> (6 - i * 2)) & 3;
            fourColours[0][d].clock[i] = pair;
            fourColours[1][d].clock[i] = (pair == 3) ? PF_3 : pair;
            high[d].clock[i] = PF_HIGH | pair;
            if (d < 16) twoColours[d].clock[i] = (d >> (3 - i)) & 1;
        }
}

void ANTReset(ANTIC *a,int lines) {
    const uint8_t *const *pages = a->pages;
    _MakeTables();
    memset(a,0,sizeof(*a));
    a->pages = pages;a->lines = lines;a->isNew = true;a->isWaiting = true;a->shape = UINT32_MAX;
}

void ANTSetMemory(ANTIC *a,const uint8_t *const *pages) { a->pages = pages; }
static inline uint8_t _Read(const ANTIC *a,uint16_t address) {
    const uint8_t *p = a->pages[address >> 8];
    return (p == NULL) ? 0xFF : p[address & 0xFF];                                  // (NULL : the chips)
}

static uint8_t _FetchList(ANTIC *a) {                                               // It can't cross 1K.
    const uint8_t d = _Read(a,a->list);
    a->list = (a->list & 0xFC00) | ((a->list + 1) & 0x03FF);
    return d;
}

// *******************************************************************************************
//
//                                    The cycles that it takes
//
// *******************************************************************************************

/**
 * @brief      Work out which cycles are ANTIC's, and so where the 6502's are.
 *
 * @param[in]  list     Bytes of the display list : 0, 1 or 3
 * @param[in]  start    The first cycle of the screen's
 * @param[in]  count    How many bytes across
 * @param[in]  every    and the cycles between them
 * @param[in]  hasScreen    The screen is read in this line,
 * @param[in]  hasShapes    and so are characters' shapes.
 */
static void KEEPINRAM(_TakeCycles)(ANTIC *a,int list,int start,int count,int every,bool hasScreen,bool hasShapes) {
    const uint32_t shape = list | (start << 2) | (count << 10) | (every << 16) | (hasScreen << 20) | (hasShapes << 21) |
                           (a->hasPlayers << 22) | (a->hasMissiles << 23);
    if (shape == a->shape) return;
    a->shape = shape;
    static struct { uint32_t shape;int free;uint8_t freeAt[ANT_CYCLES + 1]; } known[KNOWN]; // Lines of text alternate between two or three.
    const int which = (shape ^ (shape >> 5) ^ (shape >> 11) ^ (shape >> 20)) % KNOWN;
    if (known[which].free != 0 && known[which].shape == shape) {
        a->free = known[which].free;memcpy(a->freeAt,known[which].freeAt,sizeof(a->freeAt));
        return;
    }
    static uint8_t taken[ANT_CYCLES];                                               // The cycles it takes in this one
    memset(taken,0,sizeof(taken));
    if (a->hasMissiles) taken[0] = 1;
    if (a->hasPlayers) memset(taken + 2,1,4);
    if (list > 0) taken[1] = 1;
    if (list > 1) taken[6] = taken[7] = 1;
    for (int i = 0;i < count;i++) {
        const int at = start + i * every;
        if (hasScreen && at < REFRESH_LAST) taken[at] = 1;
        if (hasShapes && at + 3 < REFRESH_LAST) taken[at + 3] = 1;
    }
    for (int i = 0,next = 0;i < REFRESHES;i++) {                                    // Refreshing the memory waits for a free cycle, and is lost if the next is due.
        int at = REFRESH_AT + i * 4;
        if (at < next) continue;
        while (at < REFRESH_LAST && taken[at]) at++;
        taken[at] = 1;next = at;
    }
    a->free = 0;
    for (int i = 0;i < ANT_CYCLES;i++) if (!taken[i]) a->freeAt[a->free++] = i;
    a->freeAt[a->free] = ANT_CYCLES;
    known[which].shape = shape;known[which].free = a->free;memcpy(known[which].freeAt,a->freeAt,sizeof(a->freeAt));
}

// *******************************************************************************************
//
//                                         Its picture
//
// *******************************************************************************************

/**
 * @brief      A line of characters. Each is a byte of the screen, whose shape is in the character set.
 */
static void KEEPINRAM(_DrawText)(ANTIC *a,uint8_t *to,int count,int mode,int row) {
    if (modes[mode].rows == 16) row >>= 1;
    const bool isUpsideDown = (a->chactl & UPSIDE_DOWN) != 0;
    if (mode >= 6) {
        const uint16_t set = ((a->chbase & 0xFE) << 8) | (isUpsideDown ? row ^ 7 : row);
        for (int i = 0;i < count;i++,to += 8) {
            const uint8_t c = a->bytes[i],d = _Read(a,set + (c & 0x3F) * 8);
            const uint32_t colour = PF_0 + (c >> 6);
            const uint32_t left = twoColours[d >> 4].all * colour,right = twoColours[d & 15].all * colour;
            memcpy(to,&left,4);memcpy(to + 4,&right,4);
        }
        return;
    }
    const uint16_t set = (a->chbase & 0xFC) << 8;
    for (int i = 0;i < count;i++,to += 4) {
        const uint8_t c = a->bytes[i];
        int r = row;
        bool isBlank = false;
        if (mode == 3) {                                                            // Ten lines : small letters are two lower.
            if ((c & 0x60) == 0x60) isBlank = row < 2; else isBlank = row >= 8;
            r = row & 7;
        }
        uint8_t d = isBlank ? 0 : _Read(a,set + (c & 0x7F) * 8 + (isUpsideDown ? r ^ 7 : r));
        if (mode >= 4) { memcpy(to,&fourColours[c >> 7][d],4);continue; }
        if (c & 0x80) {
            if (a->chactl & BLANK_INVERSE) d = 0;
            if (a->chactl & INVERT) d ^= 0xFF;
        }
        memcpy(to,&high[d],4);
    }
}

static void KEEPINRAM(_DrawBytes)(const ANTIC *a,uint8_t *to,int count,int mode) {
    const int clocks = modes[mode].clocks;
    for (int i = 0;i < count;i++) {
        const uint8_t d = a->bytes[i];
        switch (modes[mode].how) {
            case DRAW_HIGH:     memcpy(to,&high[d],4);to += 4;break;
            case DRAW_FOUR:
                if (clocks == 1) { memcpy(to,&fourColours[0][d],4);to += 4;break; }
                for (int bit = 6;bit >= 0;bit -= 2,to += clocks) memset(to,(d >> bit) & 3,clocks);
                break;
            default:
                if (clocks == 1) { memcpy(to,&twoColours[d >> 4],4);memcpy(to + 4,&twoColours[d & 15],4);to += 8;break; }
                for (int bit = 7;bit >= 0;bit--,to += clocks) memset(to,(d >> bit) & 1,clocks);
                break;
        }
    }
}

// *******************************************************************************************
//
//                                           A line
//
// *******************************************************************************************

/**
 * @brief      Fetch the next instruction.
 *
 * @return     The bytes of the display list that were read
 */
static int KEEPINRAM(_NextMode)(ANTIC *a) {
    int fetched = 0;
    if (a->isWaiting) { a->row = a->lastRow = 0;return 0; }
    if (a->dmactl & LIST_ON) { a->instruction = _FetchList(a);fetched = 1; }        // (Without it, the last goes on.)
    const uint8_t i = a->instruction;
    const int mode = i & 15;
    bool isVertical = false;
    a->row = a->lastRow = 0;
    if (mode == 0) a->lastRow = (i >> 4) & 7;
    else {
        if (fetched != 0 && (mode == JUMP || (i & LOAD_SCREEN))) {
            const uint8_t low = _FetchList(a);
            const uint16_t address = low | (_FetchList(a) << 8);
            fetched = 3;
            if (mode == JUMP) { a->list = address;a->isWaiting = (i & LOAD_SCREEN) != 0; } else a->screen = address;
        }
        if (mode != JUMP) { a->lastRow = modes[mode].rows - 1;isVertical = (i & VERTICAL) != 0; }
    }
    if (isVertical && !a->wasVertical) a->row = a->vscrol;                          // The first of a scrolled part starts late,
    if (!isVertical && a->wasVertical) a->lastRow = a->vscrol;                      // and the one after it ends early.
    a->wasVertical = isVertical;
    return fetched;
}

/**
 * @brief      Players and missiles are read in every line that has a picture.
 */
static void KEEPINRAM(_FetchPlayers)(ANTIC *a) {
    a->hasPlayers = (a->dmactl & PLAYERS_ON) != 0;a->hasMissiles = a->hasPlayers || (a->dmactl & MISSILES_ON);
    if (!a->hasMissiles) return;
    const bool isOneLine = (a->dmactl & ONE_LINE) != 0;
    const int base = (a->pmbase & (isOneLine ? 0xF8 : 0xFC)) << 8,size = isOneLine ? 256 : 128;
    const int at = isOneLine ? a->line : a->line >> 1;
    a->missile = _Read(a,base + size * 3 + at);
    for (int i = 0;i < 4 && a->hasPlayers;i++) a->player[i] = _Read(a,base + size * (4 + i) + at);
}

bool KEEPINRAM(ANTLine)(ANTIC *a,int line) {
    a->line = line;
    if (line == ANT_LAST_LINE) { a->isNew = true;a->isWaiting = false;a->wasVertical = false;a->row = a->lastRow = 0; }
    if (line < ANT_FIRST_LINE || line >= ANT_LAST_LINE) {
        a->hasPlayers = a->hasMissiles = false;
        _TakeCycles(a,0,0,0,0,false,false);
        return false;
    }
    _FetchPlayers(a);
    int list = 0;
    if (a->isNew) list = _NextMode(a); else a->row = (a->row + 1) & 15;
    const bool isFirst = a->isNew;
    a->isNew = a->row == a->lastRow;

    memset(a->field,PF_NONE,ANT_CLOCKS);
    const int mode = a->isWaiting ? 0 : a->instruction & 15;
    int width = a->dmactl & WIDTH;
    if (mode < 2 || width == 0) { _TakeCycles(a,list,0,0,0,false,false);return true; }

    //
    //      A scrolled line reads as much as the next width does, and shows what fits.
    //
    static const uint8_t left[4] = { 0,64,48,44 },right[4] = { 0,192,208,222 },reads[4] = { 0,64,48,32 }; // Colour clocks
    const bool isScrolled = (a->instruction & HORIZONTAL) != 0;
    const int read = (isScrolled && width < 3) ? width + 1 : width,scroll = isScrolled ? a->hscrol : 0;
    const int every = modes[mode].every,count = (48 + read * 16) / every;
    const bool isText = modes[mode].how <= DRAW_BIG_TEXT;
    if (isFirst) {
        for (int i = 0;i < count;i++) {
            a->bytes[i] = _Read(a,a->screen);
            a->screen = (a->screen & 0xF000) | ((a->screen + 1) & 0x0FFF);          // It can't cross 4K.
        }
    }
    uint8_t *to = a->field + reads[read] + scroll;
    if (isText) _DrawText(a,to,count,mode,a->row); else _DrawBytes(a,to,count,mode);
    memset(a->field,PF_NONE,left[width]);
    memset(a->field + right[width],PF_NONE,ANT_ROOM - right[width]);
    _TakeCycles(a,list,reads[read] / 2 - (isText ? 6 : 4) + scroll / 2,count,every,isFirst,isText);
    return true;
}

bool ANTIsLastRow(const ANTIC *a) { return a->isNew && (a->instruction & INTERRUPT) && a->line >= ANT_FIRST_LINE && a->line < ANT_LAST_LINE; }

// *******************************************************************************************
//
//                                       The registers
//
// *******************************************************************************************

uint8_t ANTRead(ANTIC *a,int reg,int cycle) {
    if (reg == 11) {
        const int line = (cycle >= COUNT_CYCLE) ? a->line + 1 : a->line;
        return ((line >= a->lines) ? 0 : line) >> 1;
    }
    if (reg == 15) return a->nmist | 0x1F;
    return (reg == 12 || reg == 13) ? 0 : 0xFF;                                     // (There is no light pen.)
}

void KEEPINRAM(ANTWrite)(ANTIC *a,int reg,uint8_t d) {
    switch (reg) {
        case 0:     a->dmactl = d;break;
        case 1:     a->chactl = d;break;
        case 2:     a->list = (a->list & 0xFF00) | d;break;
        case 3:     a->list = (a->list & 0x00FF) | (d << 8);break;
        case 4:     a->hscrol = d & 15;break;
        case 5:     a->vscrol = d & 15;break;
        case 7:     a->pmbase = d;break;
        case 9:     a->chbase = d;break;
        case 14:    a->nmien = d;break;
        case 15:    a->nmist = 0;break;
    }
}
