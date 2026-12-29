#include "test.h"
#include "core/lowlevel.h"

void test_memory(void) {
    z8_dbg_load(T, NULL);
    uint8_t v;
    /* regions tile the whole address space */
    EQ(z8_regions[0].start, 0);
    for (int i = 1; i < z8_region_count; i++) EQ(z8_regions[i].start, z8_regions[i - 1].end + 1);
    EQ(z8_regions[z8_region_count - 1].end, 0xFFFF);

    CHECK(z8_bus_write(M, 0x1234, 0xAB)); CHECK(z8_bus_read(M, 0x1234, &v)); EQ(v, 0xAB);
    CHECK(M->mem.stamp[0x1234] != 0);
    CHECK(z8_bus_write(M, 0xC000, 1));
    CHECK(!z8_bus_read(M, 0xD000, &v)); CHECK(!z8_bus_write(M, 0xEFFF, 1));
    CHECK(z8_bus_read(M, 0xFF00, &v)); EQ(v, 'Z'); CHECK(!z8_bus_write(M, 0xFF00, 1));
    CHECK(!z8_bus_read(M, 0x10000, &v));
    CHECK(!(z8_mem_perms(0xF000) & PERM_X));

    /* MMIO mirrors ports */
    CHECK(z8_bus_write(M, Z8_MMIO_BASE + PORT_LED, 0x5A)); EQ(M->io.led, 0x5A);
    EQ(z8_peek(M, Z8_MMIO_BASE + PORT_LED), 0x5A);
    z8_kbd_push(&M->io.kbd, 'q');
    EQ(z8_peek(M, Z8_MMIO_BASE + PORT_KEY), 'q'); EQ(M->io.kbd.count, 1);

    /* display */
    CHECK(z8_bus_write(M, 0xF000, 0x80)); CHECK(z8_fb_get(M->io.fb, 0, 0));
    z8_io_write(&M->io, PORT_PLOTX, 9); z8_io_write(&M->io, PORT_PLOTY, 2); z8_io_write(&M->io, PORT_PLOT, 1);
    EQ(M->mem.data[0xF000 + 9], 0x40); EQ(z8_io_read(&M->io, PORT_PLOT), 1);
    z8_io_write(&M->io, PORT_DISP, 1); EQ(z8_fb_count(M->io.fb), 1022);
    z8_io_write(&M->io, PORT_DISP, 2); EQ(z8_fb_count(M->io.fb), 1024);
    z8_io_write(&M->io, PORT_DISP, 0); EQ(z8_fb_count(M->io.fb), 0);

    /* keyboard */
    z8_kbd_reset(&M->io.kbd);
    for (int i = 0; i < 40; i++) z8_kbd_push(&M->io.kbd, (uint8_t)(i + 1));
    EQ(M->io.kbd.count, Z8_KEYBUF); EQ(M->io.kbd.dropped, 8); EQ(z8_kbd_pop(&M->io.kbd), 1);

    /* deterministic RNG */
    z8_io_write(&M->io, PORT_RAND, 7); v = z8_io_read(&M->io, PORT_RAND);
    z8_io_write(&M->io, PORT_RAND, 7); EQ(z8_io_read(&M->io, PORT_RAND), v);

    /* terminal overflow keeps a bounded buffer */
    for (int i = 0; i < 20000; i++) z8_term_putc(&M->io, 'x');
    CHECK(M->io.term_len < Z8_TERM_CAP); EQ(strlen(OUTS), M->io.term_len);

    /* NASM memory helpers */
    uint8_t a[8], b[8];
    z8_mem_fill(a, 0x33, 8); EQ(a[7], 0x33);
    a[5] = 1; z8_mem_copy(b, a, 8); EQ(b[5], 1);
    EQ(z8_mem_find(a, 8, (uint8_t[]){0x33, 1}, 2), 4);
    EQ(z8_mem_find(a, 8, (uint8_t[]){9}, 1), -1);
    EQ(z8_mem_find(a, 1, (uint8_t[]){0x33, 1}, 2), -1);
    EQ(z8_mem_checksum((const uint8_t *)"abcde", 5), 0xC8F0);
    CHECK(z8_dbg_search(T, 0, (const uint8_t *)"ZERO-8", 6) == 0xFF00);
    CHECK(z8_dbg_search(T, 0xFFF0, (const uint8_t *)"ZERO-8", 6) == 0xFF00);
}
