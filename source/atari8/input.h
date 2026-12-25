// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      input.h
//      Purpose :   Keys that aren't the Atari's, gamepads, and starting tapes.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once
#include <stdint.h>
#include <stdbool.h>

void INPInitialise(void);
void INPUpdate(void);                                                               // Call it all the time
void INPFrame(void);                                                                // and this after each frame
void INPRestart(void);
void INPStartTape(void);                                                            // Restart, and load it
void INPTypeWhenReady(const char *text);                                            // Once BASIC is. \n is RETURN
