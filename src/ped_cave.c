/* Code cave for GTA VI 01.003.001 (PPSA01547): become the nearest ped, and go back.
   L3 + D-pad Up = become, L3 + D-pad Down = back. Runs on the script thread, from a jump at the start of PLAYER_PED_ID.
   Going back also moves the story character to where the ped you were stands (the game may have walked them home).
   Switch method and safety checks: firmanjml/gta6-web-menu (tools/stub/ped_switch.c), re-mapped to this build.
   The game's code is execute-only: this file must not read constants from its own section (no float literals). */
#include <stdint.h>
#include "ped_addr.h"
typedef uint64_t u64;
typedef uint32_t u32;
typedef uint8_t u8;

__asm__(".section .text.entry,\"ax\"\n.globl cave_entry\ncave_entry:\n"
        "  push %rdi\n  push %rsi\n  push %rdx\n  push %rcx\n  push %r8\n  push %r9\n  push %rax\n  push %r10\n  push %r11\n"
        "  lea cave_entry(%rip), %rdi\n  sub $" CAVE_STR ", %rdi\n  call ped_main\n"
        "  pop %r11\n  pop %r10\n  pop %rax\n  pop %r9\n  pop %r8\n  pop %rcx\n  pop %rdx\n  pop %rsi\n  pop %rdi\n"
        "  push %rbp\n  mov %rsp, %rbp\n  push %r15\n"                     /* the six displaced bytes */
        "  .byte 0xe9\n  .long (" HOOK_BACK_STR " - " CAVE_STR ") - (. + 4 - cave_entry)\n"
        ".text\n");

typedef struct { u64 *args; u64 *ret; u32 nargs, nret; } Ctx;
typedef struct { u64 objects, controls; u32 stride, cap, mask; } Pool;
#define AT(T, a) (*(T *)(a))

static inline __attribute__((always_inline)) float fimm(u32 bits) {
    float f;
    __asm__("movd %1, %0" : "=x"(f) : "r"(bits));
    return f;
}
static void position(u64 e, float *p) {                /* x and y are relative to a 32 m sector */
    float k = fimm(0x42000000u);
    p[0] = AT(float, e + 0x70) + k * (float)AT(int16_t, e + 0x7c);
    p[1] = AT(float, e + 0x74) + k * (float)AT(int16_t, e + 0x7e);
    p[2] = AT(float, e + 0x78);
}
static u64 live(const Pool *p, u32 handle) {
    u32 slot = handle & 0x1ffff;
    if (slot >= p->cap) return 0;
    u32 state = AT(u32, p->controls + (u64)slot * 4);
    if ((~state & p->mask) || (state & 0x7fe0000) != (handle & 0xfffe0000)) return 0;
    u64 obj = p->objects + (u64)slot * p->stride;
    u32 id = AT(u32, obj + 0x9c);
    if ((id & 0x1ffff) != slot || (id & 0x3e0000) != 0x60000 || AT(u8, obj + 0x30) != 3) return 0;
    return obj;
}
/* 0 = can be switched to; otherwise which check failed (1..6) */
static u32 components(u64 base, u32 id) {
    typedef u64 (*Comp)(u32);
    u64 c = ((Comp)(base + FN_TYPE_COMP))(id);
    if (!c || !AT(u64, c + 0x18)) return 1;
    c = ((Comp)(base + FN_PLAYER_COMP))(id);
    if (!c || !AT(u64, c + 0x640) || !AT(u64, c + 0x650) || !AT(u64, AT(u64, c + 0x650))) return 2;
    if (!((Comp)(base + FN_TASK_COMP))(id)) return 3;
    if (!((Comp)(base + FN_APPEAR_COMP))(id)) return 4;
    c = ((Comp)(base + FN_VEHICLE_COMP))(id);
    if (!c) return 5;
    return AT(u32, c + 0x984) != 0x1ffff ? 6 : 0;      /* 6: in a vehicle */
}

static void act(u64 base, volatile State *s, int back) {
    u64 player = AT(u64, base + D_PLAYER), pool_at = AT(u64, base + D_POOL), target = 0;
    s->status = ST_NO_PLAYER; s->detail = 0; s->near = 0;
    if (!player || !pool_at) return;
    Pool p;
    p.objects = AT(u64, pool_at); p.stride = AT(u32, pool_at + 8); p.cap = AT(u32, pool_at + 12);
    p.controls = AT(u64, pool_at + 0x20); p.mask = AT(u32, pool_at + 0x28);
    s->status = ST_BAD_POOL;
    if (!p.objects || !p.controls || !p.mask || p.stride < 0xa0 || p.stride > 0x10000 || !p.cap || p.cap > 8192) return;
    u32 slot = AT(u32, player + 0x9c) & 0x1ffff;
    if (slot >= p.cap || p.objects + (u64)slot * p.stride != player) return;
    u32 own = (AT(u32, p.controls + (u64)slot * 4) & 0x7fe0000) | slot;
    if (live(&p, own) != player) return;
    if (back) {
        s->status = ST_NO_ORIGINAL;
        if (!s->orig) return;
        s->status = ST_ORIGINAL_GONE;
        target = live(&p, s->orig_handle);
        if (!target || target != s->orig) return;
        s->status = ST_ALREADY;
        if (target == player) return;
        u32 why = components(base, AT(u32, target + 0x9c));
        s->status = ST_UNFIT; s->detail = why;
        if (why) return;
    } else {
        float me[3], at[3], best = fimm(0x44610000u);    /* 900 = 30 m squared */
        u32 near = 0, why = 0;
        position(player, me);
        for (u32 i = 0; i < p.cap; i++) {
            u32 state = AT(u32, p.controls + (u64)i * 4);
            if (~state & p.mask) continue;
            u64 obj = live(&p, (state & 0x7fe0000) | i);
            if (!obj || obj == player) continue;
            position(obj, at);
            float x = at[0] - me[0], y = at[1] - me[1], z = at[2] - me[2], d = x * x + y * y + z * z;
            if (!(d <= fimm(0x44610000u))) continue;
            near++;
            if (!(d < best)) continue;
            u32 w = components(base, AT(u32, obj + 0x9c));
            if (w) { why = w; continue; }
            best = d; target = obj;
        }
        s->near = near;
        if (!target) { s->status = ST_NOBODY; s->detail = why; return; }
    }
    float here[3];
    position(player, here);                              /* where the ped being left stands */
    u64 ref[2];
    ref[0] = 0; ref[1] = 0;
    s->status = ST_BAD_REFERENCE;
    ((void (*)(u64, u64 *, int))(base + FN_REFERENCE))(target, ref, 2);
    if (!ref[0] || ((u64 (*)(u64 *))(base + FN_RESOLVE))(ref) != target) return;
    u64 args[6], result = 0;
    args[0] = 0; args[1] = ref[0]; args[2] = ref[1]; args[3] = 0; args[4] = 0; args[5] = 0;
    Ctx call;
    call.args = args; call.ret = &result; call.nargs = 6; call.nret = 1;
    if (!back && (!s->orig || player != s->mine)) { s->orig = player; s->orig_handle = own; }   /* not a ped we took: the story character */
    s->status = ST_CALLING;
    ((void (*)(Ctx *))(base + FN_CHANGE))(&call);
    s->detail = (u32)result;
    if (AT(u64, base + D_PLAYER) != target) { s->status = ST_REJECTED; return; }
    s->status = back ? ST_BACK : ST_SWITCHED;
    if (!back) s->mine = target;
    if (back) {                                           /* bring the story character here, 1 m to the side */
        union { float f[2]; u64 q; } xy, z;
        xy.f[0] = here[0] + fimm(0x3f800000u); xy.f[1] = here[1];
        z.q = 0; z.f[0] = here[2];
        u64 move[8];
        move[0] = ref[0]; move[1] = ref[1]; move[2] = xy.q; move[3] = z.q;
        z.f[0] = fimm(0x4e6e6b28u);                       /* 1e9: keep the heading */
        move[4] = z.q; move[5] = 0; move[6] = 0; move[7] = 0;
        call.args = move; call.nargs = 8;
        ((void (*)(Ctx *))(base + FN_SET_COORDS))(&call);
    }
}

__attribute__((used)) void ped_main(u64 base) {
    volatile State *s = (volatile State *)(base + D_STATE);
    if (s->magic != STATE_MAGIC) return;
    if (__sync_lock_test_and_set(&s->busy, 1)) return;       /* also stops our own calls coming back in here */
    s->calls++;
    u32 pad = AT(u32, base + D_PAD), was = s->pad;
    s->pad = pad;
    int up = (pad & 0x1000) && !(was & 0x1000), down = (pad & 0x4000) && !(was & 0x4000);
    if ((pad & 0x200) && (up || down)) {
        ((void (*)(u64))(base + FN_LOCK))(base + D_LOCK);
        act(base, s, down);
        ((void (*)(u64))(base + FN_UNLOCK))(base + D_LOCK);
        s->seq++;
    }
    __sync_lock_release(&s->busy);
}
