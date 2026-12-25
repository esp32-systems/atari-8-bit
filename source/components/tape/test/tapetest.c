// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      tapetest.c
//      Purpose :   Tests the cassette : its bytes, its times, its signal, and odd files.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#include <stdio.h>
#include <string.h>
#include "tape_module.h"

#define CLOCK           (1789773)
static int failed = 0;
static void _Check(const char *what,bool ok) { printf("%-72s %s\n",what,ok ? "ok" : "WRONG");if (!ok) failed++; }

static int _Part(uint8_t *to,const char *name,int number,const uint8_t *data,int length) {
    memcpy(to,name,4);to[4] = length;to[5] = length >> 8;to[6] = number;to[7] = number >> 8;
    if (length > 0) memcpy(to + 8,data,length);
    return length + 8;
}

int main(void) {
    static const uint8_t first[4] = { 0x55,0x55,0xFC,0x01 },second[2] = { 0xA0,0x0F };
    uint8_t file[256];
    int size = _Part(file,"FUJI",0,(const uint8_t *)"A name",6);
    size += _Part(file + size,"baud",600,NULL,0);
    size += _Part(file + size,"data",1000,first,4);
    size += _Part(file + size,"fsk ",50,second,2);
    size += _Part(file + size,"baud",1200,NULL,0);
    size += _Part(file + size,"data",500,second,2);

    TAPE t;
    _Check("A file that isn't a tape is refused",!TAPInsert(&t,(const uint8_t *)"ABCDEFGHIJ",10,CLOCK));
    _Check("A tape isn't",TAPInsert(&t,file,size,CLOCK));
    _Check("Nothing comes with the motor off",TAPNext(&t) == TAP_NEVER && TAPRun(&t,1000000000) == -1);

    TAPSetMotor(&t,true,0);
    _Check("The first byte is after 1 second, and 10 bits at 600",TAPNext(&t) == CLOCK + 10 * CLOCK / 600);
    bool ok = true;
    for (int i = 0;i < 20;i++) ok = ok && TAPIsLow(&t,CLOCK + (int64_t)(i * 2 + 1) * CLOCK / 1200) == !(i & 1);
    _Check("Two $55s are a signal that changes with every bit",ok);
    _Check("The gap is high",!TAPIsLow(&t,CLOCK - 100) && TAPIsBetween(&t,CLOCK - 100));

    uint8_t heard[8];
    int64_t at[8];
    int count = 0;
    for (int64_t now = 0;now < 10 * CLOCK && count < 8;now += 50) {
        int d;
        while ((d = TAPRun(&t,now)) >= 0) { at[count] = now;heard[count++] = d; }
    }
    _Check("All the bytes, in order, without the odd part",count == 6 && memcmp(heard,first,4) == 0 && memcmp(heard + 4,second,2) == 0);
    const int64_t bytes = 40 * CLOCK / 600,gap = CLOCK / 2;
    _Check("The second block is after its gap, at its own speed",at[4] / 100 == (CLOCK + bytes + gap + 10 * CLOCK / 1200 + 50) / 100);
    _Check("Then it is at the end",TAPIsAtEnd(&t) && TAPNext(&t) == TAP_NEVER && TAPPercent(&t) == 100);

    TAPRewind(&t);TAPSetMotor(&t,true,0);
    TAPSetMotor(&t,false,CLOCK / 2);TAPSetMotor(&t,true,100 * (int64_t)CLOCK);
    _Check("Stopping it loses no time",TAPNext(&t) == 100 * (int64_t)CLOCK + (CLOCK - CLOCK / 2) + 10 * CLOCK / 600);

    TAPRewind(&t);TAPSetMotor(&t,true,0);
    const int64_t middle = CLOCK + 5 * CLOCK / 600;
    TAPLoseByte(&t,middle);
    int64_t now = middle;
    int d;
    while ((d = TAPRun(&t,now)) < 0) now += 50;
    _Check("A byte that is lost isn't heard, and the next is",d == 0x55 && now > CLOCK + 19 * CLOCK / 600 && now < CLOCK + 21 * CLOCK / 600);

    TAPRewind(&t);TAPSetMotor(&t,true,0);
    TAPHold(&t,5 * CLOCK);
    _Check("A block can be held",TAPNext(&t) == 5 * CLOCK + 10 * CLOCK / 600);

    TAPRewind(&t);
    int length;
    const uint8_t *block = TAPBlock(&t,&length,0);
    ok = length == 4 && memcmp(block,first,4) == 0;
    block = TAPBlock(&t,&length,0);
    _Check("Whole blocks",ok && length == 2 && memcmp(block,second,2) == 0 && TAPBlock(&t,&length,0) == NULL);

    TAPInsert(&t,file,size - 1,CLOCK);
    TAPBlock(&t,&length,0);TAPBlock(&t,&length,0);
    _Check("A file that is cut short gives what there is",length == 1 && TAPIsAtEnd(&t));
    printf("Tape %s\n",failed ? "FAILED" : "passed");
    return failed != 0;
}
