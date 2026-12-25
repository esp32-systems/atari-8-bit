// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      gtiatest.c
//      Purpose :   Tests the GTIA : colours, players, priorities, collisions, and changes in the middle of a line.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#include <stdio.h>
#include <string.h>
#include "gtia_module.h"

static int failed = 0;
static void _Check(const char *what,bool ok) { printf("%-72s %s\n",what,ok ? "ok" : "WRONG");if (!ok) failed++; }

static GTIA g;
static uint8_t space[GTI_LINE + 128],*field = space + 32;

enum { HPOSP = 0,HPOSM = 4,SIZEP = 8,GRAFP = 13,GRAFM = 17,COLPM = 18,COLPF = 22,COLBK = 26,PRIOR = 27,GRACTL = 29,HITCLR = 30 };

static void _Start(uint8_t with) {
    GTIReset(&g,false);
    memset(space,with,sizeof(space));
    for (int i = 0;i < 4;i++) { GTIWrite(&g,COLPM + i,0x12 + i * 0x10);GTIWrite(&g,COLPF + i,0x82 + i * 0x10); }
    GTIWrite(&g,COLBK,0x04);
}
static void _Line(void) { GTIStartLine(&g,field);GTIRun(&g,GTI_LINE); }
static uint8_t _At(int clock) { return g.pixels[(clock - GTI_FIRST) * 2]; }

int main(void) {
    _Start(PF_NONE);
    field[100] = PF_0;field[101] = PF_1;field[102] = PF_2;field[103] = PF_3;
    _Line();
    _Check("The background, and four colours",_At(99) == 0x04 && _At(100) == 0x82 && _At(101) == 0x92 && _At(102) == 0xA2 && _At(103) == 0xB2);

    field[100] = PF_HIGH | 2;GTIWrite(&g,COLPF + 1,0x9E);
    _Line();
    _Check("High resolution : PF2's colour, with PF1's brightness",g.pixels[136] == 0xAE && g.pixels[137] == 0xA2);

    _Start(PF_NONE);
    GTIWrite(&g,GRAFP,0x81);GTIWrite(&g,HPOSP,100);
    _Line();
    _Check("A player's 8 dots",_At(99) == 0x04 && _At(100) == 0x12 && _At(101) == 0x04 && _At(107) == 0x12 && _At(108) == 0x04);
    GTIWrite(&g,SIZEP,1);_Line();
    const bool twice = _At(100) == 0x12 && _At(101) == 0x12 && _At(102) == 0x04 && _At(114) == 0x12 && _At(115) == 0x12;
    GTIWrite(&g,SIZEP,3);_Line();
    _Check("Twice and four times the width",twice && _At(103) == 0x12 && _At(104) == 0x04 && _At(128) == 0x12 && _At(131) == 0x12 && _At(132) == 0x04);

    _Start(PF_NONE);
    GTIWrite(&g,GRAFP,0x80);GTIWrite(&g,HPOSP,60);
    GTIStartLine(&g,field);GTIRun(&g,90);GTIWrite(&g,HPOSP,150);GTIWrite(&g,COLBK,0x46);GTIRun(&g,GTI_LINE);
    _Check("One that is moved in the line is seen twice",_At(60) == 0x12 && _At(150) == 0x12);
    _Check("A colour that is changed in the line changes from there",_At(89) == 0x04 && _At(90) == 0x46);

    //
    //      Priorities : 1, players are in front of all. 4, the playfield is. 2, players 0 and 1 are, and 2 and 3 aren't.
    //
    const struct { uint8_t prior;uint8_t zero,two; } front[] = { { 1,0x12,0x32 },{ 2,0x12,0x82 },{ 4,0x82,0x82 },{ 8,0x82,0x82 } };
    bool ok = true;
    for (int i = 0;i < 4;i++) {
        _Start(PF_0);
        GTIWrite(&g,PRIOR,front[i].prior);
        GTIWrite(&g,GRAFP,0x80);GTIWrite(&g,HPOSP,100);GTIWrite(&g,GRAFP + 2,0x80);GTIWrite(&g,HPOSP + 2,120);
        _Line();
        ok = ok && _At(100) == front[i].zero && _At(120) == front[i].two;
    }
    _Check("Which is in front, for each priority",ok);
    _Start(PF_NONE);
    GTIWrite(&g,GRAFP,0x80);GTIWrite(&g,HPOSP,100);GTIWrite(&g,GRAFP + 1,0x80);GTIWrite(&g,HPOSP + 1,100);
    GTIWrite(&g,PRIOR,1);_Line();
    const uint8_t one = _At(100);
    GTIWrite(&g,PRIOR,0x21);_Line();
    _Check("Player 0 is in front of 1, or their colours are mixed",one == 0x12 && _At(100) == (0x12 | 0x22));
    _Start(PF_NONE);
    GTIWrite(&g,GRAFM,0x02);GTIWrite(&g,HPOSM,100);GTIWrite(&g,PRIOR,0x11);_Line();
    _Check("Missiles can be a fifth player, of PF3's colour",_At(100) == 0xB2);

    _Start(PF_NONE);
    field[100] = PF_2;
    GTIWrite(&g,GRAFP,0x80);GTIWrite(&g,HPOSP,100);GTIWrite(&g,GRAFP + 1,0x80);GTIWrite(&g,HPOSP + 1,100);
    GTIWrite(&g,GRAFM,0x02);GTIWrite(&g,HPOSM,100);
    _Line();
    _Check("Collisions : a player with the playfield, and with a player",GTIRead(&g,4) == 4 && GTIRead(&g,12) == 2 && GTIRead(&g,13) == 1);
    _Check("and a missile with both",GTIRead(&g,0) == 4 && GTIRead(&g,8) == 3);
    GTIWrite(&g,HITCLR,0);
    _Check("HITCLR forgets them",GTIRead(&g,4) == 0 && GTIRead(&g,12) == 0 && GTIRead(&g,0) == 0);

    _Start(PF_HIGH | 1);
    GTIWrite(&g,PRIOR,0x40);GTIWrite(&g,COLBK,0x30);_Line();
    const uint8_t sixteen = _At(100);
    GTIWrite(&g,PRIOR,0xC0);GTIWrite(&g,COLBK,0x06);_Line();
    _Check("16 shades, and 16 colours",sixteen == 0x35 && _At(100) == 0x56);
    GTIWrite(&g,PRIOR,0x80);_Line();
    _Check("9 colours : number 5 is PF1's",_At(100) == 0x92);

    _Check("It says which television it is for",(GTIRead(&g,20) & 0x0E) == 0x0E && (GTIReset(&g,true),GTIRead(&g,20) & 0x0E) == 0);
    g.consoleKeys = 6;
    _Check("START reads as 0",GTIRead(&g,31) == 6);
    printf("GTIA %s\n",failed ? "FAILED" : "passed");
    return failed != 0;
}
