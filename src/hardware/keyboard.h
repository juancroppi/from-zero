#ifndef Z8_KEYBOARD_H
#define Z8_KEYBOARD_H
#include <stdint.h>

#define Z8_KEYBUF 32
enum { Z8_KEY_UP = 0x11, Z8_KEY_DOWN = 0x12, Z8_KEY_LEFT = 0x13, Z8_KEY_RIGHT = 0x14,
       Z8_KEY_ENTER = 13, Z8_KEY_ESC = 27, Z8_KEY_BACKSPACE = 8 };

typedef struct {
    uint8_t buf[Z8_KEYBUF];
    int head, count;
    uint32_t dropped;
} Z8Keyboard;

void z8_kbd_reset(Z8Keyboard *k);
int z8_kbd_push(Z8Keyboard *k, uint8_t key); /* 0 if full */
uint8_t z8_kbd_pop(Z8Keyboard *k);           /* 0 if empty */
uint8_t z8_kbd_peek(const Z8Keyboard *k);
#endif
