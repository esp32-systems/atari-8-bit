// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      pia_module.h
//      Purpose :   The 6520 : two ports, each with a control register.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once
#include <stdint.h>
#include <stdbool.h>

enum { PIA_A,PIA_B,PIA_PORTS };

typedef struct {
    uint8_t out[PIA_PORTS],ddr[PIA_PORTS],control[PIA_PORTS];
    uint8_t in[PIA_PORTS];                                                          // What is on the pins, from outside
    bool request[PIA_PORTS];                                                        // CA1 or CB1 has asked for an interrupt.
} PIA;

void PIAReset(PIA *p);
uint8_t PIARead(PIA *p,int reg);                                                    // 0, 1 : the ports. 2, 3 : their controls
void PIAWrite(PIA *p,int reg,uint8_t d);
uint8_t PIAGetPins(const PIA *p,int port);                                          // Outputs, and inputs where it has none
bool PIAGetC2(const PIA *p,int port);                                               // CA2 or CB2, as an output. true (high) if it isn't one
void PIARequest(PIA *p,int port);                                                   // The edge that it waits for, on CA1 or CB1
bool PIAInterrupt(const PIA *p);
