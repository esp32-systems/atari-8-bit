// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      piatest.c
//      Purpose :   Tests the PIA : its ports, directions, control lines and interrupts.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#include <stdio.h>
#include "pia_module.h"

static int failed = 0;
static void _Check(const char *what,bool ok) { printf("%-72s %s\n",what,ok ? "ok" : "WRONG");if (!ok) failed++; }

int main(void) {
    PIA p;
    PIAReset(&p);
    _Check("After a reset all are inputs, and high",PIAGetPins(&p,PIA_A) == 0xFF && PIAGetPins(&p,PIA_B) == 0xFF);
    PIAWrite(&p,1,0xF0);
    _Check("With control bit 2 off, a port's address is its directions",PIARead(&p,1) == 0xF0);
    PIAWrite(&p,3,0x04);PIAWrite(&p,1,0x5A);p.in[PIA_B] = 0x0C;
    _Check("Outputs are as written, and inputs as they are",PIARead(&p,1) == 0x5C && PIAGetPins(&p,PIA_B) == 0x5C);
    _Check("The other port isn't changed",PIAGetPins(&p,PIA_A) == 0xFF);
    PIAWrite(&p,2,0x34);
    _Check("$34 makes CA2 low (the motor goes)",!PIAGetC2(&p,PIA_A));
    PIAWrite(&p,2,0x3C);
    _Check("$3C makes it high",PIAGetC2(&p,PIA_A));
    PIARequest(&p,PIA_A);
    _Check("A request shows in bit 7, but isn't an interrupt yet",(PIARead(&p,2) & 0x80) && !PIAInterrupt(&p));
    PIAWrite(&p,2,0x3D);
    _Check("With bit 0 it is one",PIAInterrupt(&p));
    PIARead(&p,0);
    _Check("Reading the port ends it",!PIAInterrupt(&p) && !(PIARead(&p,2) & 0x80));
    PIAWrite(&p,2,0xFF);
    _Check("Bits 6 and 7 of the control can't be written",(PIARead(&p,2) & 0xC0) == 0);
    printf("PIA %s\n",failed ? "FAILED" : "passed");
    return failed != 0;
}
