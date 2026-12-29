#include "test.h"

void test_execution(void) {
    const char *src = "LDI A, 1\nCALL f\nINC A\nHLT\nf: INC B\nINC B\nRET";
    t_load(src);
    EQ(T->ex.state, EX_READY);
    EQ(z8_exec_step(&T->ex), STEP_OK); EQ(T->ex.state, EX_PAUSED); EQ(R(0), 1);

    z8_exec_step_over(&T->ex); z8_exec_slice(&T->ex, 100, 0);
    EQ(M->regs.pc, 0x8006); EQ(R(1), 2); EQ(T->ex.state, EX_PAUSED);

    z8_dbg_reset(T); EQ(R(0), 0); EQ(T->trace.count, 0);
    t_steps(3); EQ(T->nframes, 1); EQ(T->frames[0].ret, 0x8006);
    z8_exec_step_out(&T->ex); z8_exec_slice(&T->ex, 100, 0);
    EQ(M->regs.pc, 0x8006); EQ(T->nframes, 0);

    z8_dbg_reset(T);
    z8_dbg_set_break(T, 0x8006, 1);
    EQ(z8_dbg_run_sync(T, 100), EX_PAUSED); EQ(T->ex.reason, STOP_BREAKPOINT); EQ(R(0), 1);
    EQ(z8_dbg_run_sync(T, 100), EX_HALTED); EQ(R(0), 2);
    EQ(z8_dbg_toggle_break(T, 0x8006), 0); EQ(T->nbreaks, 0);

    t_load("l: INC A\nJMP l");
    z8_exec_run(&T->ex);
    EQ(z8_exec_slice(&T->ex, 3000, 0), 3000);
    CHECK(!z8_dbg_edit_reg(T, 0, 1));
    z8_exec_pause(&T->ex); EQ(T->ex.state, EX_PAUSED);
    EQ(T->trace.count, Z8_TRACE_CAP); EQ(z8_trace_get(&T->trace, 0)->seq, 3000 - Z8_TRACE_CAP + 1);
    char e[64]; z8_describe_effects(&z8_trace_get(&T->trace, 0)->act, e, sizeof e); CHECK(e[0] == 'A');
    CHECK(z8_dbg_edit_reg(T, 0, 99)); EQ(R(0), 99);
    CHECK(z8_dbg_edit_mem(T, 0x10, 5)); CHECK(!z8_dbg_edit_mem(T, 0xFF00, 5));
    z8_exec_stop(&T->ex); EQ(T->ex.state, EX_STOPPED);
    z8_exec_run(&T->ex); EQ(T->ex.state, EX_STOPPED);

    t_load("l: WAIT 1\nJMP l");
    z8_exec_run(&T->ex); EQ(z8_exec_slice(&T->ex, 100, 1), 1);
}
