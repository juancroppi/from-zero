#include "test.h"

int t_checks, t_fails;
Z8Debugger *T;

void t_load(const char *src) {
    Z8Program *p = z8_assemble(src);
    for (int i = 0; i < p->ndiags; i++)
        if (!p->diags[i].warning) printf("  asm %d:%d %s\n", p->diags[i].line, p->diags[i].col, p->diags[i].msg);
    EQ(p->errors, 0);
    z8_dbg_load(T, p);
}
Z8ExecState t_run(const char *src) { t_load(src); return z8_dbg_run_sync(T, 100000); }
void t_steps(int n) { while (n--) z8_exec_step(&T->ex); }

int main(int argc, char **argv) {
    struct { const char *n; void (*f)(void); } s[] = {
        {"cpu", test_cpu}, {"memory", test_memory}, {"instructions", test_instructions},
        {"assembler", test_assembler}, {"execution", test_execution}, {"examples", test_examples}, {"audit", test_audit}, {"release", test_release}, {"i18n", test_i18n}};
    T = z8_dbg_new();
    for (size_t i = 0; i < sizeof s / sizeof *s; i++) {
        if (argc > 1 && strcmp(argv[1], s[i].n)) continue;
        int before = t_fails;
        s[i].f();
        printf("[%s] %s\n", t_fails == before ? " OK " : "FAIL", s[i].n);
    }
    printf("%d checks, %d failures\n", t_checks, t_fails);
    z8_dbg_free(T);
    return t_fails ? 1 : 0;
}
