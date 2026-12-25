// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      pia.c
//      Purpose :   The 6520 : two ports, each with a control register.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The Atari has one. On the XL and XE its port B is the memory map. CA2 is the cassette's motor, and CB2 the
//      serial port's command line.
//

#include <string.h>
#include "pia_module.h"

#define IS_DATA         (0x04)                                                      // Control : the port's address is its data, not its directions
#define IRQ_ON          (0x01)
#define C2_MANUAL       (0x30)                                                      // CA2 is an output, which is bit 3
#define C2_LEVEL        (0x08)
#define REQUESTED       (0x80)

void PIAReset(PIA *p) {
    memset(p,0,sizeof(*p));
    p->in[PIA_A] = p->in[PIA_B] = 0xFF;
}

uint8_t PIAGetPins(const PIA *p,int port) { return (p->out[port] & p->ddr[port]) | (p->in[port] & ~p->ddr[port]); }
bool PIAGetC2(const PIA *p,int port) { return (p->control[port] & C2_MANUAL) != C2_MANUAL || (p->control[port] & C2_LEVEL) != 0; }
void PIARequest(PIA *p,int port) { p->request[port] = true; }
bool PIAInterrupt(const PIA *p) {
    return (p->request[PIA_A] && (p->control[PIA_A] & IRQ_ON)) || (p->request[PIA_B] && (p->control[PIA_B] & IRQ_ON));
}

uint8_t PIARead(PIA *p,int reg) {
    const int port = reg & 1;
    if (reg & 2) return p->control[port] | (p->request[port] ? REQUESTED : 0);
    if (!(p->control[port] & IS_DATA)) return p->ddr[port];
    p->request[port] = false;
    return PIAGetPins(p,port);
}

void PIAWrite(PIA *p,int reg,uint8_t d) {
    const int port = reg & 1;
    if (reg & 2) p->control[port] = d & 0x3F;
    else if (p->control[port] & IS_DATA) p->out[port] = d;
    else p->ddr[port] = d;
}
