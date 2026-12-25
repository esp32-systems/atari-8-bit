// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      antictest.c
//      Purpose :   Tests ANTIC : the lines a display list makes, the cycles they take, scrolling and what is drawn.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#include <stdio.h>
#include <string.h>
#include "antic_module.h"
#include "gtia_module.h"

static int failed = 0;
static void _Check(const char *what,bool ok) { printf("%-72s %s\n",what,ok ? "ok" : "WRONG");if (!ok) failed++; }

static uint8_t memory[65536];
static const uint8_t *pages[256];
static ANTIC a;

static void _Start(const uint8_t *list,int length,uint8_t dmactl) {
    for (int i = 0;i < 256;i++) pages[i] = memory + i * 256;
    memcpy(memory + 0x2000,list,length);
    ANTReset(&a,262);ANTSetMemory(&a,pages);
    ANTWrite(&a,0,dmactl);ANTWrite(&a,2,0x00);ANTWrite(&a,3,0x20);ANTWrite(&a,9,0x30);
    ANTLine(&a,ANT_LAST_LINE);                                                      // The vertical blank, which starts it.
}

/**
 * @brief      How many lines each mode is, in turn. An instruction with interrupts ends where ANTIsLastRow() says.
 */
static bool _Lines(const uint8_t *want,int count) {
    int at = 0,lines = 0;
    for (int line = ANT_FIRST_LINE;at < count;line++) {
        ANTLine(&a,line);
        lines++;
        if (ANTIsLastRow(&a)) { if (lines != want[at]) { printf("%d : %d lines, not %d\n",at,lines,want[at]);return false; }at++;lines = 0; }
        if (line == ANT_LAST_LINE - 1) return false;
    }
    return true;
}

int main(void) {
    #define SCREEN 0x00,0x40
    const uint8_t blanks[] = { 0x80,0xF0,0xB0,0x41,0x00,0x20 },blankLines[] = { 1,8,4 };
    _Start(blanks,sizeof(blanks),0x22);
    _Check("Blank instructions are 1 to 8 lines",_Lines(blankLines,3));

    const uint8_t all[] = { 0xC2,SCREEN,0x83,0x84,0x85,0x86,0x87,0x88,0x89,0x8A,0x8B,0x8C,0x8D,0x8E,0x8F,0x41,0x00,0x20 };
    const uint8_t allLines[] = { 8,10,8,16,8,16,8,4,4,2,1,2,1,1 };
    _Start(all,sizeof(all),0x22);
    _Check("Modes 2 to 15 have their number of lines",_Lines(allLines,14));
    _Check("The screen is read on, by what each one uses",a.screen == 0x4000 + 40 * 4 + 20 * 2 + 10 * 2 + 20 * 3 + 40 * 3);

    //
    //      Cycles that are ANTIC's, of 114. 9 are for refreshing the memory, or 1 if there is no room.
    //
    const struct { const char *what;uint8_t list[4],dmactl;int first,next; } costs[] = {
        { "A blank line : 1 for the list, 9 to refresh",{ 0x70,0x70,0x70,0x70 },0x22,10,9 },
        { "Mode 2 : the list, 40 characters, 40 shapes, and 1. Then the shapes and 9",{ 0x02,0x02,0x02,0x02 },0x22,82,49 },
        { "Mode 2, narrow, with 32",{ 0x02,0x02,0x02,0x02 },0x21,-1,41 },
        { "Mode 6 : 20 of each",{ 0x06,0x06,0x06,0x06 },0x22,50,29 },
        { "Mode 8 : 10 bytes, once in 8 lines",{ 0x08,0x08,0x08,0x08 },0x22,20,9 },
        { "Players and missiles are 5 more",{ 0x70,0x70,0x70,0x70 },0x2E,15,14 },
        { "Missiles alone are 1",{ 0x70,0x70,0x70,0x70 },0x26,11,10 }
    };
    for (int i = 0;i < (int)(sizeof(costs) / sizeof(costs[0]));i++) {
        _Start(costs[i].list,4,costs[i].dmactl);
        ANTLine(&a,8);
        const int first = ANT_CYCLES - a.free;
        ANTLine(&a,9);
        const int next = ANT_CYCLES - a.free;
        const bool ok = (costs[i].first < 0 || first == costs[i].first) && next == costs[i].next;
        _Check(costs[i].what,ok);
        if (!ok) printf("    %d then %d, not %d then %d\n",first,next,costs[i].first,costs[i].next);
    }
    _Start(costs[0].list,4,0x22);ANTLine(&a,8);
    bool inOrder = true;
    for (int i = 1;i < a.free;i++) inOrder = inOrder && a.freeAt[i] > a.freeAt[i - 1];
    _Check("The 6502's cycles are in order, and none is ANTIC's",inOrder && a.taken[1] && a.freeAt[0] == 0 && a.freeAt[1] == 2);

    //
    //      What is drawn
    //
    memset(memory + 0x3000,0,1024);
    memory[0x3000 + 8] = 0x81;                                                      // Character 1's first line
    memset(memory + 0x4000,0,480);memory[0x4000] = 1;
    const uint8_t text[] = { 0x42,SCREEN,0x41,0x00,0x20 };
    _Start(text,sizeof(text),0x22);
    ANTLine(&a,8);
    _Check("Text starts at colour clock 48, and is high resolution",a.field[47] == PF_NONE && a.field[48] == (PF_HIGH | 2) && a.field[49] == PF_HIGH && a.field[51] == (PF_HIGH | 1));
    _Check("The normal width ends at 208",a.field[207] == PF_HIGH && a.field[208] == PF_NONE);

    memory[0x4000] = 0x1B;
    const uint8_t four[] = { 0x4E,SCREEN,0x41,0x00,0x20 };
    _Start(four,sizeof(four),0x22);
    ANTLine(&a,8);
    _Check("Mode 14 : $1B is each of the four colours",a.field[48] == PF_NONE && a.field[49] == PF_0 && a.field[50] == PF_1 && a.field[51] == PF_2);

    const uint8_t scrolled[] = { 0x5E,SCREEN,0x41,0x00,0x20 };
    memory[0x4000] = 0;memory[0x4004] = 0x1B;                                       // (It reads 48 : 4 more on each side.)
    _Start(scrolled,sizeof(scrolled),0x22);
    ANTWrite(&a,4,3);ANTLine(&a,8);
    _Check("HSCROL moves it right by colour clocks",a.field[48 + 3] == PF_NONE && a.field[49 + 3] == PF_0 && a.field[51 + 3] == PF_2);

    const uint8_t vertical[] = { 0xE2,SCREEN,0xA2,0x82,0x82,0x41,0x00,0x20 },verticalLines[] = { 5,8,4,8 };
    _Start(vertical,sizeof(vertical),0x22);
    ANTWrite(&a,5,3);
    _Check("VSCROL takes lines from the first, and leaves the rest in the one after",_Lines(verticalLines,4));

    memset(memory + 0x4FF0,0,64);memory[0x4000] = 0xC0;memory[0x5000] = 0;
    const uint8_t edge[] = { 0x4E,0xFF,0x4F,0x41,0x00,0x20 };
    _Start(edge,sizeof(edge),0x22);
    ANTLine(&a,8);
    _Check("The screen's address goes round in 4K",a.field[48 + 4] == PF_2 && a.screen == 0x4027);

    a.line = 100;
    _Check("VCOUNT is half the line, and goes on at cycle 111",ANTRead(&a,11,0) == 50 && ANTRead(&a,11,111) == 50 && (a.line = 101,ANTRead(&a,11,111)) == 51);
    printf("ANTIC %s\n",failed ? "FAILED" : "passed");
    return failed != 0;
}
