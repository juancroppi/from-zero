#ifndef Z8_TEST_H
#define Z8_TEST_H
#include <stdio.h>
#include <string.h>
#include "debugger/debugger.h"
#include "assembler/disassembler.h"

extern int t_checks, t_fails;
extern Z8Debugger *T;
#define M (&T->m)

#define CHECK(c) do { t_checks++; if (!(c)) { t_fails++; printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)
#define EQ(a, b) do { long long _a = (long long)(a), _b = (long long)(b); t_checks++; \
    if (_a != _b) { t_fails++; printf("  FAIL %s:%d: %s = %lld, expected %lld\n", __FILE__, __LINE__, #a, _a, _b); } } while (0)
#define STREQ(a, b) do { const char *_a = (a), *_b = (b); t_checks++; \
    if (strcmp(_a, _b)) { t_fails++; printf("  FAIL %s:%d: got \"%s\", expected \"%s\"\n", __FILE__, __LINE__, _a, _b); } } while (0)

void t_load(const char *src);
Z8ExecState t_run(const char *src);
void t_steps(int n);
#define R(i) (M->regs.r[i])
#define FL (M->regs.flags)
#define OUTS (M->io.term)

void test_cpu(void);
void test_memory(void);
void test_instructions(void);
void test_assembler(void);
void test_execution(void);
void test_examples(void);
void test_audit(void);
void test_release(void);
void test_i18n(void);
#endif
