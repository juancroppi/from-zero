#include "ui/application.h"
#include "core/lowlevel.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---------- boot: a genuine power-on self test ---------- */
static char boot_lines[8][80];
static int boot_ok[8], nboot;
static double boot_t0 = -1;

static void post(const char *name, int ok, const char *detail) {
    int pad = 22; /* %-22s counts bytes; compensate for two-byte UTF-8 letters */
    for (const char *c = name; *c; c++) if (((unsigned char)*c & 0xC0) == 0x80) pad++;
    snprintf(boot_lines[nboot], 80, "%-*s %s", pad, name, detail);
    boot_ok[nboot++] = ok;
}

static void run_post(void) {
    Z8Machine *m = malloc(sizeof *m);
    char d[48];
    if (!m) { post(TR("SELF TEST"), 0, TR("out of memory")); return; }
    z8_machine_reset(m);
    int ok = 1;
    for (int a = 0; a < Z8_RESERVED_BASE; a += 251) {
        uint8_t v; z8_bus_write(m, (uint32_t)a, (uint8_t)(a ^ 0x5A));
        ok &= z8_bus_read(m, (uint32_t)a, &v) && v == (uint8_t)(a ^ 0x5A);
    }
    snprintf(d, sizeof d, "%d KB", Z8_RESERVED_BASE / 1024); post(TR("RAM CHECK"), ok, d);
    ok = 1;
    for (int i = 0; i < 256; i++) ok &= Z8_ALU_VALUE(z8_alu_add((uint32_t)i, 0x37, 0)) == (uint8_t)(i + 0x37);
    post(TR("ALU (x86-64 NATIVE)"), ok, "ADD/SUB/MUL");
    snprintf(d, sizeof d, TR("%d opcodes"), OP_COUNT); post(TR("INSTRUCTION DECODER"), z8_isa_lookup(0x4A) != NULL, d);
    snprintf(d, sizeof d, "CRC %04X", z8_mem_checksum(m->mem.data + Z8_ROM_BASE, 256)); post(TR("SYSTEM ROM"), m->mem.data[Z8_ROM_BASE] == 'Z', d);
    z8_io_write(&m->io, PORT_LED, 0xA5);
    snprintf(d, sizeof d, TR("%d ports"), PORT_COUNT); post(TR("I/O BUS"), z8_peek(m, Z8_MMIO_BASE + PORT_LED) == 0xA5, d);
    snprintf(d, sizeof d, TR("%d programs"), z8_library_count()); post(TR("PROGRAM LIBRARY"), z8_library_count() > 0, d);
    free(m);
}

void screen_boot(void) {
    if (boot_t0 < 0) { boot_t0 = ui.now; run_post(); }
    double t = ui.now - boot_t0;
    Rect all = rect(0, 0, g_w, g_h);
    r_fill(all, 0x030504);
    int x = g_w / 2 - S(220), y = g_h / 2 - S(130);
    r_text_glow(FONT_BIG, x, y, "ZERO-8 BIOS", th.acc);
    r_text(FONT_UI, x, y + S(32), TR("Power-on self test"), th.dim);
    int shown = imin(nboot, (int)(t / 0.16));
    for (int i = 0; i < shown; i++) {
        r_text(FONT_CODE, x, y + S(76) + i * S(26), boot_lines[i], th.text);
        r_text_r(FONT_CODE, x + S(440), y + S(76) + i * S(26), boot_ok[i] ? "[ OK ]" : TR("[FAIL]"), boot_ok[i] ? th.acc : th.err);
    }
    r_scanlines(all, 70);
    ui.animating = 1;
    if (t > 1.7 || ui.pressed || ui.key) { app.screen = SCR_WELCOME; ui.pressed = 0; ui.key = 0; }
}

/* ---------- welcome ---------- */
static int menu_item(Rect r, const char *num, const char *title, const char *sub) {
    int hov = ui_hover(r);
    r_fill(r, hov ? mix(th.panel, th.acc, .1f) : th.panel);
    r_frame(r, hov ? th.acc : th.line2);
    r_fill(rect(r.x, r.y, S(3), r.h), hov ? th.acc : th.line2);
    r_text(FONT_BIG, r.x + S(18), r.y + (r.h - r_lh(FONT_BIG)) / 2, num, hov ? th.acc : th.faint);
    r_text(FONT_BOLD, r.x + S(64), r.y + r.h / 2 - S(18), title, hov ? th.acc : th.text);
    r_text_fit(FONT_SMALL, r.x + S(64), r.y + r.h / 2 + S(4), r.w - S(76), sub, th.dim);
    if (hov) ui.cursor = CUR_HAND;
    return ui_clicked(r);
}

/* A stylised chip whose pins carry the bytes of the ROM signature. */
static void chip(int cx, int cy, int s) {
    Rect c = rect(cx - s / 2, cy - s / 2, s, s);
    int pins = 8, step = s / (pins + 1);
    for (int i = 0; i < pins; i++) {
        int o = step * (i + 1), L = S(18) + (i % 3) * S(14);
        uint8_t b = CPU->mem.data[Z8_ROM_BASE + i];
        Color k = (b >> (i & 7) & 1) ? mix(th.bg, th.acc, .7f) : th.line2;
        r_hline(c.x - L, c.y + o, L, k); r_circle(c.x - L, c.y + o, S(3), k);
        r_hline(c.x + s, c.y + o, L, k); r_circle(c.x + s + L, c.y + o, S(3), k);
        r_vline(c.x + o, c.y - L, L, k); r_circle(c.x + o, c.y - L, S(3), k);
        r_vline(c.x + o, c.y + s, L, k); r_circle(c.x + o, c.y + s + L, S(3), k);
    }
    r_glow_rect(c, S(30), th.acc, 40);
    r_fill(c, th.panel); r_frame(c, th.acc); r_frame(inset(c, S(8)), th.line2);
    r_text_c(FONT_BIG, rect(c.x, c.y + s / 2 - S(30), s, S(30)), "ZERO-8", th.acc);
    r_text_c(FONT_SMALL, rect(c.x, c.y + s / 2 + S(4), s, S(16)), TR("8-BIT CPU"), th.dim);
    r_text_c(FONT_SMALL, rect(c.x, c.y + s / 2 + S(22), s, S(16)), fmt("%d OPS / 64K", OP_COUNT), th.faint);
}

void screen_welcome(void) {
    Rect all = rect(0, 0, g_w, g_h);
    r_fill(all, th.bg);
    r_grid(all, S(32), mix(th.bg, th.line, .4f));
    int wide = g_w > S(1000);
    int w = S(460), x = wide ? g_w / 2 - S(470) : (g_w - w) / 2;
    int ih = g_h < S(700) ? S(50) : S(58);
    int total = S(200) + 5 * (ih + S(8));
    int y = imax(S(20), (g_h - total) / 2);
    r_text_glow(FONT_TITLE, x - S(4), y, "FROM ZERO", th.acc);
    y += r_lh(FONT_TITLE) + S(4);
    r_text(FONT_BOLD, x, y, TR("A  J O U R N E Y  I N T O  T H E  M A C H I N E"), th.acc2);
    y += S(40);
    r_text(FONT_UI, x, y, TR("Explore the architecture."), th.text); y += S(20);
    r_text(FONT_UI, x, y, TR("Write your first instruction."), th.text); y += S(20);
    r_text(FONT_UI, x, y, TR("Execute your first program."), th.text); y += S(42);
    int pick = -1;
    static const char *it[5][2] = {
        {"START THE GUIDED TOUR", "Run your first program, step by step"},
        {"EXPLORE EXAMPLES", "25 programs from Hello World to Pong"},
        {"NEW PROGRAM", "Start writing ZERO-8 assembly"},
        {"OPEN PROGRAM", "Load a project, source or binary"},
        {"LEARN THE ARCHITECTURE", "How the CPU, memory and I/O work"}};
    for (int i = 0; i < 5; i++) {
        if (menu_item(rect(x, y, w, ih), fmt("0%d", i + 1), TR(it[i][0]), TR(it[i][1])) || ui_key('1' + i)) pick = i;
        y += ih + S(8);
    }
    if (ui_key(K_ENTER)) pick = 0;
    if (wide) chip(g_w / 2 + S(270), g_h / 2, S(200));
    r_text_c(FONT_SMALL, rect(0, g_h - S(36), g_w, S(20)), TR("Press 1-5 to choose"), th.faint);

    /* language selector, drawn after the menu so keyboard order is unchanged */
    Rect les = rect(g_w - S(196), S(16), S(88), S(28)), len = rect(g_w - S(104), S(16), S(88), S(28));
    r_text_r(FONT_SMALL, les.x - S(12), les.y + (les.h - r_lh(FONT_SMALL)) / 2, "Idioma / Language", th.dim);
    if (ui_button(les, "Español", z8_lang() == Z8_LANG_ES ? BTN_ACTIVE : BTN_NORMAL)) app_set_lang(Z8_LANG_ES);
    if (ui_button(len, "English", z8_lang() == Z8_LANG_EN ? BTN_ACTIVE : BTN_NORMAL)) app_set_lang(Z8_LANG_EN);
    switch (pick) {
    case 0: app_start_tour(); break;
    case 1: app_load_example(0); app.side = SIDE_EXAMPLES; app.show_side = 1; break;
    case 2: app_new(); break;
    case 3: app_open(); break;
    case 4: if (!DBG->prog) app_load_example(0); app.screen = SCR_WORK; app.view = VIEW_LEARN; break;
    }
    if (DBG->prog && ui_key(K_ESC)) app.screen = SCR_WORK;
}

/* ---------- learn ---------- */
static const struct { const char *title, *body; } lessons[] = {
    {"What is a computer?",
     "At its core a computer is a machine that repeats three steps very quickly: fetch an instruction from memory, "
     "decode what it means, and execute it.\n\n"
     "ZERO-8 is a small but complete computer. It has a processor (CPU), 64 kilobytes of memory, and a few devices "
     "such as a text terminal, a keyboard, eight LEDs and a pixel display.\n\n"
     "Everything you see in this application is the real state of that machine."},
    {"Bits, bytes and hex",
     "A bit is a single 0 or 1. Eight bits make a byte, which can hold any number from 0 to 255.\n\n"
     "Binary is long to read, so programmers use hexadecimal (base 16). Each hex digit stands for four bits:\n\n"
     "    decimal 181  =  binary 1011 0101  =  hex 0xB5\n\n"
     "In the assembler you can write 181, 0b10110101 or 0xB5. They all mean the same byte. "
     "The same bits can also be read as a signed number (-75) or as a character."},
    {"Registers",
     "Registers are tiny storage slots inside the CPU. ZERO-8 has four general-purpose 8-bit registers: A, B, C and D.\n\n"
     "    LDI A, 10     ; put 10 into A\n"
     "    MOV B, A      ; copy A into B\n"
     "    ADD A, B      ; A = A + B\n\n"
     "Two 16-bit registers keep the machine on track. PC, the program counter, points at the next instruction. "
     "SP, the stack pointer, points at the top of the stack."},
    {"Flags and decisions",
     "After arithmetic the CPU records facts about the result in single-bit flags:\n\n"
     "    Z  the result was zero\n"
     "    C  an unsigned carry or borrow happened\n"
     "    N  bit 7 of the result is set\n"
     "    V  a signed overflow happened\n"
     "    I  interrupts are enabled\n\n"
     "Conditional jumps read these flags. CMP A, 5 followed by JZ equal jumps only when A equals 5. "
     "This is how every if-statement and loop is built."},
    {"Memory",
     "Memory is a row of 65,536 numbered bytes. Each number is an address.\n\n"
     "    0x0000-0x7BFF  general RAM\n"
     "    0x7C00-0x7FFF  stack\n"
     "    0x8000-0xBFFF  program and data\n"
     "    0xC000-0xCFFF  expansion RAM\n"
     "    0xD000-0xEFFF  reserved (access faults)\n"
     "    0xF000-0xF07F  video framebuffer\n"
     "    0xF080-0xF08B  I/O registers\n"
     "    0xFF00-0xFFFF  system ROM (read only)\n\n"
     "Use LDM A, [addr] to load and STM [addr], A to store. [table+B] adds register B to the address."},
    {"The stack and calls",
     "The stack is a last-in, first-out pile in memory. PUSH puts a byte on top and POP takes it off.\n\n"
     "CALL pushes the address of the following instruction and jumps to a subroutine. RET pops that address "
     "and continues where the caller left off.\n\n"
     "Popping an empty stack or pushing onto a full one stops the CPU with a fault."},
    {"Input and output",
     "Devices are attached to numbered ports. OUT writes a byte to a port and IN reads one.\n\n"
     "    OUT A, TEXT   ; print character\n"
     "    IN  A, KEY    ; read a key, 0 if none\n"
     "    OUT A, LED    ; light the LEDs\n\n"
     "PRINT and INPUT are conveniences: PRINT shows a string or a number, and INPUT waits for a key. "
     "The Hardware view lists every port."},
    {"Assembly and machine code",
     "The CPU only understands numbers. The assembler translates each line you write into bytes:\n\n"
     "    LDI A, 10   ->  02 00 0A\n\n"
     "02 is the opcode for LDI, 00 selects register A and 0A is the value 10. "
     "The column beside the editor shows these bytes.\n\n"
     "Directives control the assembler: .org sets the address, .db stores bytes, .asciz stores a string, "
     "and NAME = value defines a constant. Comments start with a semicolon."},
    {"Debugging",
     "F5 run / pause        F7 assemble\n"
     "F11 step into         F10 step over\n"
     "Shift+F11 step out    Ctrl+R reset\n"
     "F9 toggle breakpoint  Shift+F5 stop\n"
     "F1 instruction help   Ctrl+G go to address\n"
     "Ctrl+S save           Ctrl+O open\n"
     "Ctrl+N new            Ctrl+E export\n"
     "Ctrl+1..7 views       Ctrl+B sidebar\n"
     "Ctrl+/ comment        Ctrl+D duplicate line\n"
     "Ctrl+Tab next pane    Tab next control\n"
     "F12 open menu         Esc leave editor\n\n"
     "Lower the speed to watch a program run one instruction at a time. While paused you can click registers, "
     "bits and flags to change them."},
};
#define NLESSONS (int)(sizeof lessons / sizeof *lessons)

static const struct { const char *title, *body; } lessons_es[NLESSONS] = {
    {"¿Qué es una computadora?",
     "En esencia, una computadora es una máquina que repite tres pasos muy rápido: busca una instrucción en memoria, "
     "decodifica lo que significa y la ejecuta.\n\n"
     "ZERO-8 es una computadora pequeña pero completa. Tiene un procesador (CPU), 64 kilobytes de memoria y algunos "
     "dispositivos, como una terminal de texto, un teclado, ocho LEDs y una pantalla de píxeles.\n\n"
     "Todo lo que ves en esta aplicación es el estado real de esa máquina."},
    {"Bits, bytes y hex",
     "Un bit es un único 0 o 1. Ocho bits forman un byte, que puede guardar cualquier número del 0 al 255.\n\n"
     "El binario es largo de leer, así que se usa hexadecimal (base 16). Cada dígito hex representa cuatro bits:\n\n"
     "    decimal 181  =  binario 1011 0101  =  hex 0xB5\n\n"
     "En el ensamblador podés escribir 181, 0b10110101 o 0xB5. Todos representan el mismo byte. "
     "Los mismos bits también se pueden leer como un número con signo (-75) o como un carácter."},
    {"Registros",
     "Los registros son pequeños espacios de almacenamiento dentro de la CPU. ZERO-8 tiene cuatro registros de "
     "propósito general de 8 bits: A, B, C y D.\n\n"
     "    LDI A, 10     ; pone 10 en A\n"
     "    MOV B, A      ; copia A en B\n"
     "    ADD A, B      ; A = A + B\n\n"
     "Dos registros de 16 bits mantienen el rumbo de la máquina. PC, el contador de programa, apunta a la próxima "
     "instrucción. SP, el puntero de pila, apunta a la cima de la pila."},
    {"Banderas y decisiones",
     "Después de una operación aritmética, la CPU anota datos sobre el resultado en banderas de un bit:\n\n"
     "    Z  el resultado fue cero\n"
     "    C  hubo acarreo o préstamo sin signo\n"
     "    N  el bit 7 del resultado vale 1\n"
     "    V  hubo desbordamiento con signo\n"
     "    I  las interrupciones están habilitadas\n\n"
     "Los saltos condicionales leen estas banderas. CMP A, 5 seguido de JZ equal salta solo cuando A vale 5. "
     "Así se construye cada condicional y cada bucle."},
    {"Memoria",
     "La memoria es una fila de 65.536 bytes numerados. Cada número es una dirección.\n\n"
     "    0x0000-0x7BFF  RAM general\n"
     "    0x7C00-0x7FFF  pila\n"
     "    0x8000-0xBFFF  programa y datos\n"
     "    0xC000-0xCFFF  RAM de expansión\n"
     "    0xD000-0xEFFF  reservada (acceder provoca un fallo)\n"
     "    0xF000-0xF07F  memoria de video\n"
     "    0xF080-0xF08B  registros de E/S\n"
     "    0xFF00-0xFFFF  ROM del sistema (solo lectura)\n\n"
     "Usá LDM A, [dir] para cargar y STM [dir], A para guardar. [table+B] suma el registro B a la dirección."},
    {"La pila y las llamadas",
     "La pila es una zona de memoria donde lo último que entra es lo primero que sale. PUSH pone un byte arriba y POP lo saca.\n\n"
     "CALL apila la dirección de la instrucción siguiente y salta a una subrutina. RET desapila esa dirección "
     "y continúa donde había quedado quien llamó.\n\n"
     "Desapilar de una pila vacía o apilar en una llena detiene la CPU con un fallo."},
    {"Entrada y salida",
     "Los dispositivos están conectados a puertos numerados. OUT escribe un byte en un puerto e IN lee uno.\n\n"
     "    OUT A, TEXT   ; imprime un carácter\n"
     "    IN  A, KEY    ; lee una tecla, 0 si no hay\n"
     "    OUT A, LED    ; enciende los LEDs\n\n"
     "PRINT e INPUT son atajos: PRINT muestra una cadena o un número, e INPUT espera una tecla. "
     "La vista Hardware lista todos los puertos."},
    {"Ensamblador y bytes",
     "La CPU solo entiende números. El ensamblador traduce cada línea que escribís a bytes:\n\n"
     "    LDI A, 10   ->  02 00 0A\n\n"
     "02 es el opcode de LDI, 00 selecciona el registro A y 0A es el valor 10. "
     "La columna junto al editor muestra estos bytes.\n\n"
     "Las directivas controlan el ensamblador: .org fija la dirección, .db guarda bytes, .asciz guarda una cadena "
     "y NOMBRE = valor define una constante. Los comentarios empiezan con punto y coma."},
    {"Depuración",
     "F5 ejecutar / pausar    F7 ensamblar\n"
     "F11 paso a paso         F10 pasar por encima\n"
     "Shift+F11 salir de sub. Ctrl+R reiniciar\n"
     "F9 punto de interrup.   Shift+F5 detener\n"
     "F1 ayuda de instr.      Ctrl+G ir a dirección\n"
     "Ctrl+S guardar          Ctrl+O abrir\n"
     "Ctrl+N nuevo            Ctrl+E exportar\n"
     "Ctrl+1..7 vistas        Ctrl+B panel lateral\n"
     "Ctrl+/ comentar         Ctrl+D duplicar línea\n"
     "Ctrl+Tab otro panel     Tab otro control\n"
     "F12 abrir menú          Esc salir del editor\n\n"
     "Bajá la velocidad para ver un programa ejecutarse de a una instrucción. En pausa podés hacer clic en "
     "registros, bits y banderas para cambiarlos."},
};
#define L_TITLE(i) TR2(lessons[i].title, lessons_es[i].title)
#define L_BODY(i) TR2(lessons[i].body, lessons_es[i].body)

void panel_learn(Rect r) {
    r_fill(r, th.inset);
    int nav = z8_lang() == Z8_LANG_ES && r.w > S(700) ? S(260) : S(210);
    r_fill(rect(r.x, r.y, nav, r.h), th.panel); r_vline(r.x + nav, r.y, r.h, th.line);
    Rect nv = rect(r.x, r.y, nav, r.h);
    ui_scroll(nv, &app.scroll[9], NLESSONS * S(32) + S(20));
    r_clip(nv);
    for (int i = 0; i < NLESSONS; i++) {
        Rect b = rect(r.x, r.y + S(10) + i * S(32) - app.scroll[9], nav, S(32));
        int sel = app.learn_page == i;
        if (sel) { r_fill(b, mix(th.panel, th.acc, .12f)); r_fill(rect(b.x, b.y, S(2), b.h), th.acc); }
        else if (ui_hover(b)) r_fill(b, th.panel2);
        int done = app.lessons_done >> i & 1;
        r_text_fit(FONT_UI, b.x + S(14), b.y + (b.h - r_lh(FONT_UI)) / 2, nav - S(done ? 52 : 20), L_TITLE(i), sel ? th.acc : th.dim);
        if (done) { r_text_r(FONT_SMALL, b.x + nav - S(14), b.y + (b.h - r_lh(FONT_SMALL)) / 2, "[x]", th.acc); ui_tip(b, TR("%s (completed)"), L_TITLE(i)); }
        if (ui_hover(b)) ui.cursor = CUR_HAND;
        if (ui_clicked(b)) { app.learn_page = i; app.scroll[7] = 0; }
    }
    r_unclip();
    Rect body = rect(r.x + nav + 1, r.y, r.w - nav - 1, r.h);
    int w = imin(body.w - S(60), S(640)), x = body.x + S(30);
    int h = r_wrap(FONT_CODE, 0, 0, w, L_BODY(app.learn_page), 0, 0);
    ui_scroll(body, &app.scroll[7], h + S(150));
    r_clip(body);
    int y = body.y + S(28) - app.scroll[7];
    const char *title = L_TITLE(app.learn_page);
    if (r_text_w(FONT_BIG, title) <= w) r_text(FONT_BIG, x, y, title, th.acc);
    else r_text_fit(FONT_BOLD, x, y + S(4), w, title, th.acc);
    y += S(48);
    y += r_wrap(FONT_CODE, x, y, w, L_BODY(app.learn_page), th.text, 1) + S(20);
    if (app.learn_page < NLESSONS - 1) { if (ui_button(rect(x, y, S(120), S(30)), TR("NEXT >"), BTN_PRIMARY)) { app.lessons_done |= 1u << app.learn_page; app.learn_page++; app.scroll[7] = 0; } }
    else if (ui_button(rect(x, y, S(180), S(30)), TR("TRY A PROGRAM"), BTN_PRIMARY)) { app.lessons_done |= 1u << app.learn_page; app.view = VIEW_CODE; }
    r_unclip();
}

/* ---------- guided tour ---------- */
static const struct { const char *title, *body; } tour[TOUR_STEPS] = {
    {"This is a program", "Each line is one instruction for the CPU. LDI loads a number into a register, ADD adds two registers, and PRINT shows the result. The amber line runs next."},
    {"Machine code", "The assembler turned your text into these bytes. The CPU reads the bytes, not the text. The first column is the memory address."},
    {"Take one step", "Click STEP (or press F11). The CPU will execute exactly one instruction: LDI A, 10."},
    {"Registers", "Register A now holds 0x0A, which is 10. Changed values glow amber. Step twice more to load B and add them."},
    {"Run to the end", "A should now be 30 (0x1E). Click RUN (or press F5) to let the CPU finish the program on its own."},
    {"Output", "The terminal shows what the program printed. Try changing the numbers in the editor and running it again."},
    {"Keep exploring", "More programs and challenges live here. The tabs above the editor open the CPU diagram, memory and hardware views."},
};

static Rect tour_box;

int tour_blocks_input(void) { return app.tour >= 0 && inside(tour_box, ui.mx, ui.my); }

void draw_tour(void) {
    if (app.tour < 0) return;
    uint64_t n = CPU->instructions;
    if (app.tour == 2 && n >= 1) app.tour = 3;
    if (app.tour == 3 && n >= 3) app.tour = 4;
    if (app.tour == 4 && DBG->ex.state == EX_HALTED) app.tour = 5;
    Rect t = app.tour_target[app.tour];
    r_glow_rect(t, S(16), th.acc3, 90);
    r_frame(t, th.acc3); r_frame(inset(t, 1), th.acc3);

    int w = S(360), h = r_wrap(FONT_UI, 0, 0, w - S(36), TR(tour[app.tour].body), 0, 0) + S(110);
    int x, y;
    if (t.x + t.w + w + S(20) < g_w) { x = t.x + t.w + S(16); y = t.y; }
    else if (t.x - w - S(20) > 0) { x = t.x - w - S(16); y = t.y; }
    else { x = t.x + S(20); y = t.y + t.h + S(12); }
    if (app.tour == 0) { x = t.x + S(60); y = t.y + t.h + S(110); }
    if (app.tour == 5) { x = t.x + S(40); y = t.y - h - S(12); }
    x = iclamp(x, S(8), g_w - w - S(8)); y = iclamp(y, S(8), g_h - h - S(8));
    tour_box = rect(x, y, w, h);
    r_fill_a(rect(x + 4, y + 6, w, h), 0, 140);
    r_fill(tour_box, th.panel2); r_frame(tour_box, th.acc3);
    r_textf(FONT_SMALL, x + S(18), y + S(14), th.acc3, TR("GUIDED TOUR  %d/%d"), app.tour + 1, TOUR_STEPS);
    r_text(FONT_BOLD, x + S(18), y + S(34), TR(tour[app.tour].title), th.text);
    r_wrap(FONT_UI, x + S(18), y + S(60), w - S(36), TR(tour[app.tour].body), mix(th.text, th.dim, .2f), 1);
    int by = y + h - S(40);
    int waiting = app.tour >= 2 && app.tour <= 4;
    if (ui_button(rect(x + w - S(118), by, S(100), S(28)), app.tour == TOUR_STEPS - 1 ? TR("FINISH") : waiting ? TR("SKIP") : TR("NEXT"), waiting ? 0 : BTN_PRIMARY))
        if (++app.tour == TOUR_STEPS) app.tour = -1;
    if (ui_button(rect(x + S(12), by, S(90), S(28)), TR("END TOUR"), BTN_GHOST)) app.tour = -1;
}
