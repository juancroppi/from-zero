#include "keyboard.h"
#include <string.h>

void z8_kbd_reset(Z8Keyboard *k) { memset(k, 0, sizeof *k); }

int z8_kbd_push(Z8Keyboard *k, uint8_t key) {
    if (!key) return 0;
    if (k->count == Z8_KEYBUF) { k->dropped++; return 0; }
    k->buf[(k->head + k->count) % Z8_KEYBUF] = key;
    k->count++;
    return 1;
}

uint8_t z8_kbd_pop(Z8Keyboard *k) {
    if (!k->count) return 0;
    uint8_t v = k->buf[k->head];
    k->head = (k->head + 1) % Z8_KEYBUF;
    k->count--;
    return v;
}

uint8_t z8_kbd_peek(const Z8Keyboard *k) { return k->count ? k->buf[k->head] : 0; }
