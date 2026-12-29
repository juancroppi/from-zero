/* Behavioral validation of challenge solutions using hidden input cases. */
#ifndef Z8_CHALLENGE_H
#define Z8_CHALLENGE_H
#include "library.h"
#include "assembler/assembler.h"

#define Z8_CHALLENGE_BUDGET 50000 /* instructions per hidden case */

typedef struct {
    int passed;
    int cases, cases_passed;
    char summary[200]; /* one line for the status bar */
    char detail[200];  /* extra explanation, may be empty */
} Z8ChallengeResult;

/* Runs `prog` on a private machine for every hidden case of the challenge.
 * The caller's machine and program are not modified. Returns out->passed. */
int z8_challenge_check(const Z8Example *e, const Z8Program *prog, Z8ChallengeResult *out);
#endif
