// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      atari_keyboard.c
//      Purpose :   The Atari's keyboard and joysticks, from USB ones, and typing by itself.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The letters, digits and RETURN are where they are on a PC. Others give what is on the PC's key, if the Atari has it. And :
//
//          F2 OPTION       F4 START        F6 HELP                 `  the inverse video key (with the Atari's sign)
//          F3 SELECT       F5 RESET        F7 or Pause  BREAK      Home  clears the screen
//
//      Gamepads are the joysticks. The number pad is the first one too, with 0 or the right Alt for its button.
//

#include <string.h>
#include "common_module.h"
#include "atari_machine.h"
#include "keyboard_module.h"
#include "usb_keycodes.h"

#define SHIFT           (0x40)                                                      // Of a key's code
#define CONTROL         (0x80)
#define NONE            (0xFF)
#define HELP            (17)
#define PADS            (4)

static const struct { uint8_t key,code,shifted; } keyMap[] = {                      // shifted NONE : the same key, with SHIFT
    { KEY_L,0,NONE },{ KEY_J,1,NONE },{ KEY_K,5,NONE },{ KEY_O,8,NONE },{ KEY_P,10,NONE },{ KEY_U,11,NONE },{ KEY_I,13,NONE },
    { KEY_V,16,NONE },{ KEY_C,18,NONE },{ KEY_B,21,NONE },{ KEY_X,22,NONE },{ KEY_Z,23,NONE },{ KEY_N,35,NONE },{ KEY_M,37,NONE },
    { KEY_R,40,NONE },{ KEY_E,42,NONE },{ KEY_Y,43,NONE },{ KEY_T,45,NONE },{ KEY_W,46,NONE },{ KEY_Q,47,NONE },{ KEY_F,56,NONE },
    { KEY_H,57,NONE },{ KEY_D,58,NONE },{ KEY_G,61,NONE },{ KEY_S,62,NONE },{ KEY_A,63,NONE },
    { KEY_1,31,NONE },{ KEY_2,30,NONE },{ KEY_3,26,NONE },{ KEY_4,24,NONE },{ KEY_5,29,NONE },{ KEY_6,27,NONE },{ KEY_7,51,NONE },
    { KEY_8,53,NONE },{ KEY_9,48,NONE },{ KEY_0,50,NONE },
    { KEY_ENTER,12,NONE },{ KEY_KPENTER,12,NONE },{ KEY_SPACE,33,NONE },{ KEY_ESC,28,NONE },{ KEY_TAB,44,NONE },{ KEY_BACKSPACE,52,NONE },
    { KEY_CAPSLOCK,60,NONE },{ KEY_GRAVE,39,NONE },{ KEY_F6,HELP,NONE },
    { KEY_SEMICOLON,2,NONE },{ KEY_APOSTROPHE,51|SHIFT,30|SHIFT },{ KEY_MINUS,14,NONE },{ KEY_EQUAL,15,6 },
    { KEY_LEFTBRACE,32|SHIFT,32|SHIFT },{ KEY_RIGHTBRACE,34|SHIFT,34|SHIFT },{ KEY_BACKSLASH,6|SHIFT,15|SHIFT },
    { KEY_COMMA,32,54 },{ KEY_DOT,34,55 },{ KEY_SLASH,38,NONE },{ KEY_KPASTERISK,7,7 },{ KEY_KPPLUS,6,6 },
    { KEY_UP,14|CONTROL,14|CONTROL },{ KEY_DOWN,15|CONTROL,15|CONTROL },{ KEY_LEFT,6|CONTROL,6|CONTROL },{ KEY_RIGHT,7|CONTROL,7|CONTROL },
    { KEY_INSERT,55|CONTROL,55|SHIFT },{ KEY_DELETE,52|CONTROL,52|SHIFT },{ KEY_HOME,54|SHIFT,54|SHIFT }
};
#define KEYS            ((int)(sizeof(keyMap) / sizeof(keyMap[0])))

static uint8_t pads[PADS],held[PADS];                                               // Gamepads, and what control.py says
static uint8_t heldConsole = 0;

// *******************************************************************************************
//
//                                          Typing
//
// *******************************************************************************************

static const char typeChars[] = "lj;k+*op\nui-=vcbxz436\x1B" "521, .nm/r\teytwq907\x7F" "8<>fhdgsa" "!\"#$%&'@()[]\\^_:?|";
static const uint8_t typeCodes[] = {
    0,1,2,5,6,7,8,10,12,11,13,14,15,16,18,21,22,23,24,26,27,28,29,30,31,32,33,34,35,37,38,40,44,42,43,45,46,47,48,50,51,52,53,54,55,56,57,58,61,62,63,
    31|SHIFT,30|SHIFT,26|SHIFT,24|SHIFT,29|SHIFT,27|SHIFT,51|SHIFT,53|SHIFT,48|SHIFT,50|SHIFT,32|SHIFT,34|SHIFT,6|SHIFT,7|SHIFT,14|SHIFT,2|SHIFT,38|SHIFT,15|SHIFT
};
_Static_assert(sizeof(typeChars) == sizeof(typeCodes) + 1,"Each character has a key");

#define CONTROL_LETTERS (0x80)                                                      // $81 is CTRL and A, and so on
#define DOWN_FRAMES     (3)
#define KEY_FRAMES      (6)
#define LINE_FRAMES     (15)                                                        // After RETURN, for BASIC to do it

static char typing[512];
static int typeAt = -1,typeFrame = 0;                                               // -1 : not typing

/**
 * @brief      Type some text : a key every 6 frames. Letters are typed without SHIFT, so they are what CAPS makes them.
 */
void KEYType(const char *text) {
    strncpy(typing,text,sizeof(typing) - 1);
    typeAt = typeFrame = 0;
}
bool KEYIsTyping(void) { return typeAt >= 0; }

/**
 * @return     The code of the key that is being typed, or -1
 */
static int _Typed(void) {
    if (typeAt < 0) return -1;
    const uint8_t c = typing[typeAt];
    if (c == '\0') { typeAt = -1;return -1; }
    int code = -1;
    if (typeFrame < DOWN_FRAMES) {
        const bool isControl = c > CONTROL_LETTERS && c <= CONTROL_LETTERS + 26;
        const char *p = strchr(typeChars,isControl ? c - CONTROL_LETTERS + 'a' - 1 : (c >= 'A' && c <= 'Z') ? c + 32 : c);
        if (p != NULL) code = typeCodes[p - typeChars] | (isControl ? CONTROL : 0);
    }
    if (++typeFrame >= ((c == '\n') ? LINE_FRAMES : KEY_FRAMES)) { typeFrame = 0;typeAt++; }
    return code;
}

// *******************************************************************************************
//
//                                      What is pressed
//
// *******************************************************************************************

void KEYSetPad(int n,uint8_t bits) { pads[n & 3] = bits; }
void KEYHoldPad(int n,uint8_t bits) { held[n & 3] = bits; }
void KEYHoldConsole(uint8_t keys) { heldConsole = keys; }

uint8_t KEYGetPad(int n) {
    uint8_t bits = pads[n] | held[n];
    if (n == 0) {                                                                   // The number pad is the first joystick too.
        if (KBDIsUSBKeyDown(KEY_KP8)) bits |= PAD_UP;
        if (KBDIsUSBKeyDown(KEY_KP2)) bits |= PAD_DOWN;
        if (KBDIsUSBKeyDown(KEY_KP4)) bits |= PAD_LEFT;
        if (KBDIsUSBKeyDown(KEY_KP6)) bits |= PAD_RIGHT;
        if (KBDIsUSBKeyDown(KEY_KP0) || KBDIsUSBKeyDown(KEY_RIGHTALT)) bits |= PAD_FIRE;
    }
    if ((bits & (PAD_LEFT | PAD_RIGHT)) == (PAD_LEFT | PAD_RIGHT)) bits &= ~PAD_LEFT;
    return bits;
}

void KEYUpdate(void) {
    static bool wasBreak = false,wasReset = false;
    const bool isShift = KBDIsUSBKeyDown(KEY_LEFTSHIFT) || KBDIsUSBKeyDown(KEY_RIGHTSHIFT);
    const bool isControl = KBDIsUSBKeyDown(KEY_LEFTCTRL) || KBDIsUSBKeyDown(KEY_RIGHTCTRL);
    static int last = -1;                                                           // The key that is down, as it is in the table
    int code = -1;
    if (last >= 0 && !KBDIsUSBKeyDown(keyMap[last].key)) last = -1;
    for (int i = 0;i < KEYS && last < 0;i++) if (KBDIsUSBKeyDown(keyMap[i].key)) last = i; // (POKEY sees one at a time.)
    if (last >= 0) {
        code = (isShift && keyMap[last].shifted != NONE) ? keyMap[last].shifted : keyMap[last].code | (isShift ? SHIFT : 0);
        if (isControl) code |= CONTROL;
    }
    const int typed = _Typed();
    if (typed >= 0) code = typed;
    POKKey(&atari.pokey,code,isShift || (typed >= 0 && (typed & SHIFT)));
    atari.gtia.consoleKeys = 7 & ~((KBDIsUSBKeyDown(KEY_F4) ? CONSOLE_START : 0) | (KBDIsUSBKeyDown(KEY_F3) ? CONSOLE_SELECT : 0) |
                                   (KBDIsUSBKeyDown(KEY_F2) ? CONSOLE_OPTION : 0) | heldConsole);
    const bool isBreak = KBDIsUSBKeyDown(KEY_F7) || KBDIsUSBKeyDown(KEY_PAUSE),isReset = KBDIsUSBKeyDown(KEY_F5);
    if (isBreak && !wasBreak) POKBreak(&atari.pokey);
    if (isReset && !wasReset) ATAPressReset();
    wasBreak = isBreak;wasReset = isReset;
}
