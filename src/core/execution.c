#include "execution.h"
#include "i18n/i18n.h"
#include <string.h>

const int z8_speeds[Z8_SPEED_COUNT] = {1, 2, 5, 20, 200, 5000, 0};
const char *const z8_speed_names[Z8_SPEED_COUNT] = {"1/s", "2/s", "5/s", "20/s", "200/s", "5K/s", "MAX"};

const char *z8_exec_state_name(Z8ExecState s) {
    static const char *n[] = {"IDLE", "READY", "RUNNING", "PAUSED", "AWAIT INPUT", "HALTED", "FAULT", "STOPPED"};
    return TR(n[s]);
}
const char *z8_stop_reason_name(Z8StopReason r) {
    static const char *n[] = {"", "Paused by user", "Breakpoint hit", "BRK instruction", "Step complete",
                              "Program halted", "CPU fault", "Budget exhausted"};
    return TR(n[r]);
}

void z8_exec_init(Z8Exec *e, Z8Machine *m) { memset(e, 0, sizeof *e); e->m = m; }

void z8_exec_ready(Z8Exec *e) { e->state = EX_READY; e->mode = RUN_FREE; e->reason = STOP_NONE; e->skip_break = 0; }

int z8_exec_active(const Z8Exec *e) { return e->state == EX_RUNNING || e->state == EX_INPUT; }

static int runnable(const Z8Exec *e) {
    return e->state == EX_READY || e->state == EX_PAUSED || e->state == EX_RUNNING || e->state == EX_INPUT;
}

static Z8StepResult one(Z8Exec *e) {
    Z8StepResult r = z8_step(e->m);
    if (r != STEP_FAULT && r != STEP_WAIT_INPUT && e->on_step) e->on_step(e->user, &e->m->last);
    if (r == STEP_FAULT) { e->state = EX_FAULT; e->reason = STOP_FAULT; }
    else if (r == STEP_HALT) { e->state = EX_HALTED; e->reason = STOP_HALT; }
    return r;
}

Z8StepResult z8_exec_step(Z8Exec *e) {
    if (!runnable(e)) return e->state == EX_FAULT ? STEP_FAULT : STEP_HALT;
    e->mode = RUN_FREE;
    Z8StepResult r = one(e);
    if (r != STEP_FAULT && r != STEP_HALT) {
        e->state = EX_PAUSED;
        e->reason = r == STEP_BREAK ? STOP_BRK : STOP_STEP;
    }
    return r;
}

void z8_exec_run(Z8Exec *e) {
    if (!runnable(e)) return;
    e->state = EX_RUNNING; e->mode = RUN_FREE; e->reason = STOP_NONE; e->skip_break = 1;
}

void z8_exec_step_over(Z8Exec *e) {
    if (!runnable(e)) return;
    Z8Insn in;
    if (z8_fetch(e->m, e->m->regs.pc, &in) == FAULT_NONE && in.def->op == OP_CALL) {
        z8_exec_run(e);
        e->mode = RUN_OVER;
        e->over_addr = (uint16_t)(in.addr + in.def->length);
        e->over_sp = e->m->regs.sp;
    } else z8_exec_step(e);
}

void z8_exec_step_out(Z8Exec *e) {
    if (!runnable(e)) return;
    if (e->m->call_depth <= 0) { z8_exec_step(e); return; }
    z8_exec_run(e);
    e->mode = RUN_OUT;
    e->out_depth = e->m->call_depth - 1;
}

void z8_exec_pause(Z8Exec *e) {
    if (z8_exec_active(e)) { e->state = EX_PAUSED; e->reason = STOP_USER; e->mode = RUN_FREE; }
}

void z8_exec_stop(Z8Exec *e) {
    if (e->state != EX_IDLE) { e->state = EX_STOPPED; e->reason = STOP_USER; e->mode = RUN_FREE; }
}

int z8_exec_slice(Z8Exec *e, int budget, int yield_frames) {
    int n = 0;
    while (n < budget && z8_exec_active(e)) {
        uint16_t pc = e->m->regs.pc;
        /* An interrupt is serviced before the instruction at PC; check the breakpoint afterwards. */
        int irq = e->m->io.irq_pending && (e->m->regs.flags & Z8_FLAG_I);
        if (!irq && !e->skip_break && e->breaks && (e->breaks[pc >> 3] >> (pc & 7) & 1)) {
            e->state = EX_PAUSED; e->reason = STOP_BREAKPOINT; e->mode = RUN_FREE;
            break;
        }
        Z8StepResult r = one(e);
        if (r == STEP_WAIT_INPUT) { e->state = EX_INPUT; break; }
        if (!irq) e->skip_break = 0;
        if (r == STEP_FAULT) break;
        n++;
        if (r == STEP_HALT) break;
        e->state = EX_RUNNING;
        if (r == STEP_BREAK) { e->state = EX_PAUSED; e->reason = STOP_BRK; e->mode = RUN_FREE; break; }
        if ((e->mode == RUN_OVER && e->m->regs.pc == e->over_addr && e->m->regs.sp >= e->over_sp) ||
            (e->mode == RUN_OUT && e->m->call_depth <= e->out_depth)) {
            e->state = EX_PAUSED; e->reason = STOP_STEP; e->mode = RUN_FREE;
            break;
        }
        if (r == STEP_FRAME && yield_frames) break;
    }
    return n;
}
