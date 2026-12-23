"""P0138 (B0235): the movie capture's loop runs on its own thread, not on a job worker (Store MP and ZM, both renderers)."""
import struct

import faithful_cases as F  # noqa: F401  (puts tests/differential on the path)
import test_r_state as R
from unicorn import x86_const as x86

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
PATCH = "P0138"
NAME = "yuv420_captureCallback"
THREAD = 0x7A7A


def batch(size):
    def setup(w):
        w.u32(R.B10_JQ_WCMD_OBJ + 8, size)
        w.u64(R.B10_JQ_BATCH_OBJ + 8, R.WORKER_CMD_OBJ)
        w.write(R.B10_JQ_BATCH_OBJ + 0x34, struct.pack("<Q", R.B10_JQ_WCMD_OBJ))
    return setup


def run(ctx, fn, args=None, size=4, thread=THREAD, setup=None):
    """The result, and what happened in order: the loop run here, a thread made (with its procedure), a handle closed,
    the job's data freed."""
    seen = []

    def create(m, mu):
        seen.append("thread")
        run.procedure = mu.reg_read(x86.UC_X86_REG_R8)
        mu.reg_write(x86.UC_X86_REG_RAX, thread)

    def close(m, mu):
        seen.append(("close", mu.reg_read(x86.UC_X86_REG_RCX)))
        mu.reg_write(x86.UC_X86_REG_RAX, 1)

    def loop(mu):
        seen.append("loop")
        return 0
    ctx.imports({"kernel32.dll!CreateThread": (create, 6), "kernel32.dll!CloseHandle": (close, 1)})
    fakes = ctx.hooks({"WebM_Capture_Thread": loop,
                       "jqFreeBatchData": lambda mu: (seen.append(("free", mu.reg_read(x86.UC_X86_REG_RCX))), 0)[1]})
    got = ctx.m.call(fn, [R.B10_JQ_BATCH_OBJ] if args is None else args, "int", batch(size), fakes)
    return got[0], seen


def check_capture_the_original_holds_the_worker(ctx):
    assert run(ctx, ctx.original(NAME)) == (0, ["loop"]), "the original no longer runs the loop as the job"


def check_capture_loop_on_its_own_thread(ctx):
    assert run(ctx, ctx.enhanced(NAME)) == (0, ["thread", ("close", THREAD)])
    assert run(ctx, run.procedure, [0]) == (0, ["loop"])


def check_capture_without_a_thread(ctx):
    assert run(ctx, ctx.enhanced(NAME), thread=0) == (0, ["thread", "loop"])


def check_capture_large_job_data_is_freed(ctx):
    for fn in (ctx.original(NAME), ctx.enhanced(NAME)):
        for size, freed in ((0xD0, False), (0xD1, True)):
            assert (("free", R.WORKER_CMD_OBJ) in run(ctx, fn, size=size)[1]) == freed, (hex(fn), size)


CHECKS = [check_capture_the_original_holds_the_worker, check_capture_loop_on_its_own_thread,
          check_capture_without_a_thread, check_capture_large_job_data_is_freed]
