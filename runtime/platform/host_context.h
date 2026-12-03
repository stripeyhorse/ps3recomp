/*
 * ps3recomp - stack switching for hosts without the ucontext routines
 *
 * iOS declares getcontext, makecontext and swapcontext, but as Apple publishes libplatform they only work on macOS.
 * This gives the users of those names (cellFiber, a title's own coroutines) the same calls over a small arm64 switch of
 * what a C call must preserve: x19-x30, sp, d8-d15 and the floating-point control register. No signal mask, and at most
 * two int arguments for the entry function.
 *
 * Off iOS this is <ucontext.h>, unless PS3RECOMP_ASM_CONTEXT is defined, which is how the switch is tested on a Mac.
 */
#ifndef PS3RECOMP_HOST_CONTEXT_H
#define PS3RECOMP_HOST_CONTEXT_H

#if defined(__APPLE__)
#  include <TargetConditionals.h>
#endif
#if defined(__APPLE__) && defined(__aarch64__) && (TARGET_OS_IPHONE || defined(PS3RECOMP_ASM_CONTEXT))

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

typedef struct ps3_context {
    void* sp;
    struct { void* ss_sp; size_t ss_size; } uc_stack;
    struct ps3_context* uc_link;   /* must stay NULL: an entry function never returns */
} ps3_context;

__attribute__((naked, noinline, unused))
static void ps3_context_switch(void** save_sp, void* load_sp)
{
    __asm__ volatile(
        "sub  sp, sp, #176\n"
        "stp  x19, x20, [sp, #0]\n"
        "stp  x21, x22, [sp, #16]\n"
        "stp  x23, x24, [sp, #32]\n"
        "stp  x25, x26, [sp, #48]\n"
        "stp  x27, x28, [sp, #64]\n"
        "stp  x29, x30, [sp, #80]\n"
        "stp  d8,  d9,  [sp, #96]\n"
        "stp  d10, d11, [sp, #112]\n"
        "stp  d12, d13, [sp, #128]\n"
        "stp  d14, d15, [sp, #144]\n"
        "mrs  x9, fpcr\n"
        "str  x9, [sp, #160]\n"
        "mov  x9, sp\n"
        "str  x9, [x0]\n"
        "mov  sp, x1\n"
        "ldp  x19, x20, [sp, #0]\n"
        "ldp  x21, x22, [sp, #16]\n"
        "ldp  x23, x24, [sp, #32]\n"
        "ldp  x25, x26, [sp, #48]\n"
        "ldp  x27, x28, [sp, #64]\n"
        "ldp  x29, x30, [sp, #80]\n"
        "ldp  d8,  d9,  [sp, #96]\n"
        "ldp  d10, d11, [sp, #112]\n"
        "ldp  d12, d13, [sp, #128]\n"
        "ldp  d14, d15, [sp, #144]\n"
        "ldr  x9, [sp, #160]\n"
        "msr  fpcr, x9\n"
        "add  sp, sp, #176\n"
        "ret\n");
}

static inline int ps3_getcontext(ps3_context* c) { memset(c, 0, sizeof *c); return 0; }

/* The first switch to a new context lands here: x19 and x20 are the entry's arguments, x21 the entry. */
__attribute__((naked, noinline, unused))
static void ps3_context_start(void)
{
    __asm__ volatile("mov x0, x19\n" "mov x1, x20\n" "mov x29, #0\n" "mov x30, #0\n" "br x21\n");
}

__attribute__((unused))
static void ps3_makecontext(ps3_context* c, void (*entry)(void), int argc, ...)
{
    uintptr_t top = ((uintptr_t)c->uc_stack.ss_sp + c->uc_stack.ss_size) & ~(uintptr_t)15;
    uint64_t* frame = (uint64_t*)(top - 176);
    uint64_t fpcr;
    memset(frame, 0, 176);
    __asm__ volatile("mrs %0, fpcr" : "=r"(fpcr));
    va_list ap;
    va_start(ap, argc);
    for (int i = 0; i < argc && i < 2; i++) frame[i] = va_arg(ap, unsigned);
    va_end(ap);
    frame[2]  = (uint64_t)(uintptr_t)entry;
    frame[11] = (uint64_t)(uintptr_t)ps3_context_start;   /* x30 */
    frame[20] = fpcr;
    c->sp = frame;
}

static inline int ps3_swapcontext(ps3_context* from, const ps3_context* to)
{
    ps3_context_switch(&from->sp, to->sp);
    return 0;
}

static inline int ps3_setcontext(const ps3_context* to)
{
    void* unused;
    ps3_context_switch(&unused, to->sp);
    return 0;
}

#define ucontext_t  ps3_context
#define setcontext  ps3_setcontext
#define getcontext  ps3_getcontext
#define makecontext ps3_makecontext
#define swapcontext ps3_swapcontext
#define PS3_HOST_CONTEXT_ASM 1

#else
#  include <ucontext.h>
#endif
#endif /* PS3RECOMP_HOST_CONTEXT_H */
