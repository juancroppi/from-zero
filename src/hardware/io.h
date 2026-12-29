#ifndef Z8_IO_H
#define Z8_IO_H
#include <stdint.h>
#include "keyboard.h"
#include "display.h"

enum {
    PORT_TEXT = 0, PORT_KEY = 1, PORT_LED = 2, PORT_DISP = 3, PORT_KEYS = 4,
    PORT_PLOTX = 5, PORT_PLOTY = 6, PORT_PLOT = 7, PORT_RAND = 8, PORT_TIMER = 9,
    PORT_VECL = 10, PORT_VECH = 11, PORT_COUNT = 12
};

#define Z8_TERM_CAP 8192
#define Z8_TIMER_UNIT 64
#define Z8_DEFAULT_VECTOR 0xBF00
#define Z8_RAND_SEED 0xACE1

typedef struct {
    const char *name;
    const char *on_read;
    const char *on_write;
} Z8PortInfo;
extern const Z8PortInfo z8_ports[PORT_COUNT];

typedef struct {
    char term[Z8_TERM_CAP];
    int term_len;
    uint64_t term_total; /* characters ever written */
    uint8_t last_char;
    Z8Keyboard kbd;
    uint8_t led, disp_cmd, plot_x, plot_y;
    uint16_t lfsr;
    uint8_t timer;
    int32_t timer_left;
    int irq_pending;
    uint16_t vector;
    uint8_t *fb; /* points into the memory array */
    uint32_t fb_writes;
    uint32_t io_ops;
} Z8IO;

void z8_io_reset(Z8IO *io, uint8_t *fb);
int z8_io_valid(int port);
int z8_port_parse(const char *name);
/* Validate a write without side effects. */
int z8_io_can_write(int port, uint8_t v);
uint8_t z8_io_read(Z8IO *io, int port);
uint8_t z8_io_peek(const Z8IO *io, int port); /* side-effect free */
void z8_io_write(Z8IO *io, int port, uint8_t v);
void z8_term_putc(Z8IO *io, uint8_t c);
void z8_term_clear(Z8IO *io);
void z8_io_tick(Z8IO *io, int cycles);
#endif
