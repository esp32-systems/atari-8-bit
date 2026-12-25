// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      pokey_module_local.h
//      Purpose :   What the two parts of POKEY share.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once
#include <stdint.h>
#include <stdbool.h>

#define POK_LONG        (131071)                                                    // The noises' lengths
#define POK_SHORT       (511)

uint32_t POKPeriod(const uint8_t *reg,int channel);                                 // Cycles from zero to zero
uint8_t POKNoise(int64_t time,bool isShort);                                        // RANDOM, so long after it started
extern uint8_t *pokNoise17,*pokNoise9;                                              // A bit in each byte (as many as above, and 8)
extern uint8_t pokNoise4[15],pokNoise5[31];
