#include "test.h"
#include "project/challenge.h"
#include "project/settings.h"
#include "project/project.h"

static void expect(const char *id, const char *src, int pass, const char *frag) {
    Z8Program *p = z8_assemble(src);
    EQ(p->errors, 0);
    Z8ChallengeResult r;
    int got = z8_challenge_check(z8_library_find(id), p, &r);
    if (got != pass || (frag && !strstr(r.summary, frag))) printf("  %s: %s | %s\n", id, r.summary, r.detail);
    EQ(got, pass);
    CHECK(r.summary[0] != 0);
    if (frag) CHECK(strstr(r.summary, frag) != NULL);
    if (!pass) CHECK(r.detail[0] != 0);
    z8_program_free(p);
}

#define NL "\nnl: .asciz \"\\n\"\ngo: .asciz \"Liftoff!\""
#define VAL "\nvalue: .db 0b10110111"
#define NUMS "\nnums: .db 3, 8, 15, 22, 7, 30, 11"

static void challenges(void) {
    /* alternative valid solutions */
    expect("c1_double", "LDI A, 21\nSHL A\nPRINT A\nHLT", 1, NULL);
    expect("c1_double", "LDI A, 21\nADD A, A\nPRINT A\nHLT", 1, NULL);
    expect("c1_double", "NOP\nLDI A, 21\nMOV B, A\nROL B\nPRINT B\nHLT", 1, NULL);
    expect("c2_countdown", "LDI A, 5\nl: PRINT A\nPRINT nl\nDEC A\nJNZ l\nPRINT go\nHLT" NL, 1, NULL);
    expect("c2_countdown", "LDI A, 5\nMOV C, A\nl: PRINT C\nPRINT nl\nLOOP l\nPRINT go\nPRINT nl\nHLT" NL, 1, NULL);
    expect("c3_count_bits", "LDM A, [value]\nl: CMP A, 0\nJZ e\nSHR A\nADC B, C\nJMP l\ne: PRINT B\nHLT" VAL, 1, NULL);
    expect("c3_count_bits", "LDM D, [value]\nLDI C, 8\nl: TEST D, 1\nJZ s\nINC A\ns: ROR D\nLOOP l\nPRINT A\nHLT" VAL, 1, NULL);
    expect("c4_sum_evens", "l: LDM A, [nums+B]\nTEST A, 1\nJNZ s\nADD D, A\ns: INC B\nCMP B, 7\nJNZ l\nPRINT D\nHLT" NUMS, 1, NULL);
    expect("c4_sum_evens", "LDI C, 7\nl: LDM A, [nums-1+C]\nMOV B, A\nSHR B\nJC s\nADD D, A\ns: LOOP l\nPRINT D\nHLT" NUMS, 1, NULL);

    /* hardcoded answers */
    expect("c1_double", "LDI A, 21\nLDI A, 42\nPRINT A\nHLT", 0, "Hidden test");
    expect("c1_double", "LDI A, 21\nADD A, 21\nPRINT A\nHLT", 0, "Hidden test");
    expect("c1_double", "PRINT m\nHLT\nm: .asciz \"42\"", 0, "loads the input");
    expect("c2_countdown", "LDI A, 5\nPRINT m\nHLT\nm: .asciz \"5\\n4\\n3\\n2\\n1\\nLiftoff!\"", 0, "Hidden test");
    expect("c3_count_bits", "LDI B, 6\nPRINT B\nHLT" VAL, 0, "Hidden test");
    expect("c4_sum_evens", "LDI D, 60\nPRINT D\nHLT" NUMS, 0, "Hidden test");

    /* incorrect implementations */
    expect("c3_count_bits", "LDM A, [value]\nLDI C, 7\nl: SHR A\nADC B, D\nLOOP l\nPRINT B\nHLT" VAL, 0, "expected");
    expect("c4_sum_evens", "LDM A, [nums+1]\nLDM B, [nums+3]\nADD A, B\nLDM B, [nums+5]\nADD A, B\nPRINT A\nHLT" NUMS, 0, "Hidden test");
    expect("c4_sum_evens", "LDI C, 7\nl: LDM A, [nums-1+C]\nTEST A, 1\nJNZ s\nCMP A, 128\nJNC s\nADD D, A\ns: LOOP l\nPRINT D\nHLT" NUMS, 0, "Hidden test");
    expect("c1_double", "LDI A, 21\nLDI B, 2\nMUL A, B\nPRINT A\nHLT", 0, "MUL");

    /* invalid programs */
    expect("c1_double", "; nothing", 0, "no instructions");
    expect("c1_double", "LDI A, 21\nl: JMP l", 0, "did not finish");
    expect("c1_double", "LDI A, 21\nDIV A, B\nHLT", 0, "Division by zero on line 2");
    expect("c1_double", "LDI A, 21\nINPUT B\nHLT", 0, "keyboard");
    expect("c1_double", "LDI A, 21\nBRK\nHLT", 0, "BRK");
    expect("c3_count_bits", "HLT", 0, "'value'");
    expect("c4_sum_evens", "HLT\nnums: .db 1, 2", 0, "'nums'");
    /* a loop that only terminates for the visible input */
    expect("c2_countdown", "LDI A, 5\nLDI B, 5\nl: PRINT B\nPRINT nl\nDEC B\nDEC A\nJNZ l\nPRINT go\nHLT" NL, 0, "Hidden test");

    for (int i = 0; i < z8_library_count(); i++) {
        const Z8Example *e = z8_library_get(i);
        if (e->goal[0]) expect(e->id, e->source, 0, "expected");
    }
}

static void settings(void) {
    Z8Settings a, b; char buf[1024], buf2[1024];
    z8_settings_default(&a);
    a.theme = 2; a.crt = 1; a.show_side = 0; a.left_w = 300; a.lessons = 0x1A5;
    z8_settings_mark_solved(&a, "c1_double"); z8_settings_mark_solved(&a, "c3_count_bits"); z8_settings_mark_solved(&a, "c1_double");
    z8_settings_format(&a, buf, sizeof buf);
    CHECK(z8_settings_parse(&b, buf) > 0);
    z8_settings_format(&b, buf2, sizeof buf2);
    STREQ(buf, buf2);
    CHECK(z8_settings_solved(&b, "c3_count_bits")); CHECK(!z8_settings_solved(&b, "c1"));

    EQ(z8_settings_parse(&b, "garbage\ntheme=1"), 0); EQ(b.theme, 0);
    EQ(z8_settings_parse(&b, ""), 0);
    z8_settings_parse(&b, "FROMZERO-SETTINGS 1\r\ntheme=99\r\ncrt=x\r\nleft_w=-5\r\nbottom_h=99999999999\r\nlessons=70000\r\n"
                          "solved=,,bad id,ok_1\r\nnoequals\r\nfuture=1\r\nmem_fmt=2");
    EQ(b.theme, 0); EQ(b.crt, 0); EQ(b.left_w, 230); EQ(b.bottom_h, 230); EQ(b.lessons, 0); EQ(b.mem_fmt, 2);
    STREQ(b.solved, "ok_1");

    const char *path = "fz_test_settings.ini";
    remove(path);
    CHECK(!z8_settings_load(&b, path)); EQ(b.show_side, 1);
    CHECK(!z8_settings_load(&b, ""));
    CHECK(z8_settings_save(&a, path)); CHECK(z8_settings_load(&b, path)); EQ(b.theme, 2);
    CHECK(z8_write_file(path, "\xFF\0\x01", 3)); CHECK(!z8_settings_load(&b, path)); EQ(b.theme, 0);
    remove(path);
    CHECK(!z8_settings_save(&a, "no_such_dir/settings.ini"));
}

void test_release(void) { challenges(); settings(); }
