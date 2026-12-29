#include "io.h"
#include <ctype.h>
#include <string.h>

const Z8PortInfo z8_ports[PORT_COUNT] = {
    {"TEXT", "Last character written", "Append a character to the terminal"},
    {"KEY", "Next key code, or 0 if none", "Inject a key code into the buffer"},
    {"LED", "Current LED pattern", "Set the 8 LEDs (bit 7 leftmost)"},
    {"DISP", "Last display command", "0 clear, 1 invert, 2 fill the display"},
    {"KEYS", "Number of buffered keys", "Discard all buffered keys"},
    {"PLOTX", "Plot X coordinate", "Set plot X (0-31, wraps)"},
    {"PLOTY", "Plot Y coordinate", "Set plot Y (0-31, wraps)"},
    {"PLOT", "Pixel at (X,Y): 0 or 1", "Set pixel at (X,Y): 0 off, else on"},
    {"RAND", "Next pseudo-random byte", "Reseed the generator (0 = default seed)"},
    {"TIMER", "Timer setting", "Interrupt every n*64 cycles (0 = off)"},
    {"VECL", "Interrupt vector low byte", "Set interrupt vector low byte"},
    {"VECH", "Interrupt vector high byte", "Set interrupt vector high byte"},
};

void z8_io_reset(Z8IO *io, uint8_t *fb) {
    memset(io, 0, sizeof *io);
    io->fb = fb;
    io->lfsr = Z8_RAND_SEED;
    io->vector = Z8_DEFAULT_VECTOR;
}

int z8_io_valid(int port) { return port >= 0 && port < PORT_COUNT; }

int z8_port_parse(const char *name) {
    for (int i = 0; i < PORT_COUNT; i++) {
        const char *a = z8_ports[i].name, *b = name;
        while (*a && toupper((unsigned char)*b) == *a) { a++; b++; }
        if (!*a && !*b) return i;
    }
    return -1;
}

int z8_io_can_write(int port, uint8_t v) {
    if (!z8_io_valid(port)) return 0;
    if (port == PORT_DISP && v > Z8_DISP_FILL) return 0;
    return 1;
}

void z8_term_putc(Z8IO *io, uint8_t c) {
    io->last_char = c;
    io->term_total++;
    if (c == '\r') return;
    if (c == 8) { if (io->term_len) io->term[--io->term_len] = 0; return; }
    if (io->term_len >= Z8_TERM_CAP - 1) {
        int drop = Z8_TERM_CAP / 2;
        memmove(io->term, io->term + drop, io->term_len - drop);
        io->term_len -= drop;
    }
    if (c == '\t') c = ' ';
    else if (c != '\n' && (c < 32 || c > 126)) c = '.';
    io->term[io->term_len++] = (char)c;
    io->term[io->term_len] = 0;
}

void z8_term_clear(Z8IO *io) { io->term_len = 0; io->term[0] = 0; }

static uint16_t lfsr_next(uint16_t s) {
    for (int i = 0; i < 8; i++) {
        int lsb = s & 1;
        s >>= 1;
        if (lsb) s ^= 0xB400;
    }
    return s;
}

uint8_t z8_io_peek(const Z8IO *io, int port) {
    switch (port) {
    case PORT_TEXT: return io->last_char;
    case PORT_KEY: return z8_kbd_peek(&io->kbd);
    case PORT_LED: return io->led;
    case PORT_DISP: return io->disp_cmd;
    case PORT_KEYS: return (uint8_t)io->kbd.count;
    case PORT_PLOTX: return io->plot_x;
    case PORT_PLOTY: return io->plot_y;
    case PORT_PLOT: return (uint8_t)z8_fb_get(io->fb, io->plot_x, io->plot_y);
    case PORT_RAND: return (uint8_t)lfsr_next(io->lfsr);
    case PORT_TIMER: return io->timer;
    case PORT_VECL: return io->vector & 0xFF;
    case PORT_VECH: return io->vector >> 8;
    }
    return 0;
}

uint8_t z8_io_read(Z8IO *io, int port) {
    io->io_ops++;
    if (port == PORT_KEY) return z8_kbd_pop(&io->kbd);
    if (port == PORT_RAND) { io->lfsr = lfsr_next(io->lfsr); return (uint8_t)io->lfsr; }
    return z8_io_peek(io, port);
}

void z8_io_write(Z8IO *io, int port, uint8_t v) {
    io->io_ops++;
    switch (port) {
    case PORT_TEXT: z8_term_putc(io, v); break;
    case PORT_KEY: z8_kbd_push(&io->kbd, v); break;
    case PORT_LED: io->led = v; break;
    case PORT_DISP: io->disp_cmd = v; z8_fb_command(io->fb, v); io->fb_writes++; break;
    case PORT_KEYS: z8_kbd_reset(&io->kbd); break;
    case PORT_PLOTX: io->plot_x = v & 31; break;
    case PORT_PLOTY: io->plot_y = v & 31; break;
    case PORT_PLOT: z8_fb_set(io->fb, io->plot_x, io->plot_y, v != 0); io->fb_writes++; break;
    case PORT_RAND: io->lfsr = v ? (uint16_t)(v * 0x0101u) : Z8_RAND_SEED; break;
    case PORT_TIMER: io->timer = v; io->timer_left = v * Z8_TIMER_UNIT; io->irq_pending = 0; break;
    case PORT_VECL: io->vector = (uint16_t)((io->vector & 0xFF00) | v); break;
    case PORT_VECH: io->vector = (uint16_t)((io->vector & 0x00FF) | v << 8); break;
    }
}

void z8_io_tick(Z8IO *io, int cycles) {
    if (!io->timer) return;
    io->timer_left -= cycles;
    if (io->timer_left <= 0) {
        io->irq_pending = 1;
        int period = io->timer * Z8_TIMER_UNIT;
        while (io->timer_left <= 0) io->timer_left += period;
    }
}
