/* Execution controller: run modes, stepping strategies and pacing. */
#ifndef Z8_EXECUTION_H
#define Z8_EXECUTION_H
#include "cpu.h"

typedef enum { EX_IDLE, EX_READY, EX_RUNNING, EX_PAUSED, EX_INPUT, EX_HALTED, EX_FAULT, EX_STOPPED } Z8ExecState;
typedef enum { RUN_FREE, RUN_OVER, RUN_OUT } Z8RunMode;
typedef enum { STOP_NONE, STOP_USER, STOP_BREAKPOINT, STOP_BRK, STOP_STEP, STOP_HALT, STOP_FAULT, STOP_BUDGET } Z8StopReason;

typedef struct Z8Exec Z8Exec;
struct Z8Exec {
    Z8Machine *m;
    Z8ExecState state;
    Z8RunMode mode;
    Z8StopReason reason;
    uint16_t over_addr;
    uint16_t over_sp;
    int out_depth;
    int skip_break; /* ignore a breakpoint on the first instruction after resuming */
    const uint8_t *breaks; /* optional 64K bitmap (8192 bytes) */
    void (*on_step)(void *user, const Z8Activity *a);
    void *user;
};

void z8_exec_init(Z8Exec *e, Z8Machine *m);
void z8_exec_ready(Z8Exec *e);
Z8StepResult z8_exec_step(Z8Exec *e);
void z8_exec_run(Z8Exec *e);
void z8_exec_step_over(Z8Exec *e);
void z8_exec_step_out(Z8Exec *e);
void z8_exec_pause(Z8Exec *e);
void z8_exec_stop(Z8Exec *e);
/* Execute up to `budget` instructions. Stops early on WAIT when `yield_frames`.
 * Returns the number of instructions executed. */
int z8_exec_slice(Z8Exec *e, int budget, int yield_frames);
int z8_exec_active(const Z8Exec *e);
const char *z8_exec_state_name(Z8ExecState s);
const char *z8_stop_reason_name(Z8StopReason r);

/* Speed presets in instructions per second; 0 means unlimited. */
#define Z8_SPEED_COUNT 7
extern const int z8_speeds[Z8_SPEED_COUNT];
extern const char *const z8_speed_names[Z8_SPEED_COUNT];
#endif
