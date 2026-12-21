/* Runs the built cave bytes on the Mac (x86_64 under Rosetta) against a fake game: clang -arch x86_64 */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include "ped_addr.h"
#include "ped_cave.h"
static uint8_t *base, ents[16][0x200], comp[16][0xa00], ucomp[16][0x20];
static uint32_t ctl[16]; static uint64_t one = 1, last_arg; static int locks, unlocks, changes;
static struct { uint8_t *objects; uint32_t stride, cap; uint8_t pad0[16]; uint32_t *controls; uint32_t mask; } pool = { ents[0], 0x200, 16, {0}, ctl, 1 };
static void f_lock(uint64_t l) { assert(l == (uint64_t)base + D_LOCK); locks++; }
static void f_unlock(uint64_t l) { assert(l == (uint64_t)base + D_LOCK); unlocks++; }
static uint8_t *f_comp(uint32_t id) { return comp[id & 0x1ffff]; }
static void f_ref(uint8_t *t, uint64_t *ref, int kind) { assert(kind == 2); ref[0] = (uint64_t)t; ref[1] = 77; }
static uint64_t f_resolve(uint64_t *ref) { return ref[0]; }
typedef struct { uint64_t *args, *ret; uint32_t nargs, nret; } Ctx;
static void f_change(Ctx *c) {
    assert(c->nargs == 6 && c->nret == 1 && c->args[0] == 0 && c->args[2] == 77 && !c->args[3] && !c->args[4] && !c->args[5]);
    last_arg = c->args[1]; changes++; *c->ret = 1; *(uint64_t *)(base + D_PLAYER) = c->args[1];
}
static int moves; static float moved[3];
static void f_move(Ctx *c) {
    float h; memcpy(&h, &c->args[4], 4);
    assert(c->nargs == 8 && c->args[1] == 77 && h == 1e9f && !c->args[5] && !c->args[6] && !c->args[7] && *(uint64_t *)(base + D_PLAYER) == c->args[0]);
    memcpy(moved, &c->args[2], 8); memcpy(moved + 2, &c->args[3], 4); moves++;
}
static void thunk(uint32_t rva, void *fn) {
    uint8_t t[12] = {0x48, 0xb8, 0, 0, 0, 0, 0, 0, 0, 0, 0xff, 0xe0};
    memcpy(t + 2, &fn, 8); memcpy(base + rva, t, 12);
}
static void ped(int i, float x, int sector, int type) {
    memset(ents[i], 0, sizeof ents[i]); ents[i][0x30] = type;
    uint32_t id = 0x60000 | i; memcpy(ents[i] + 0x9c, &id, 4);
    memcpy(ents[i] + 0x70, &x, 4); int16_t s = sector; memcpy(ents[i] + 0x7c, &s, 2);
    ctl[i] = (3u << 17) | 1;
    memset(comp[i], 0, sizeof comp[i]);
    *(uint64_t *)(comp[i] + 0x18) = 1; *(uint64_t *)(comp[i] + 0x640) = 1; *(uint64_t **)(comp[i] + 0x650) = &one;
    *(uint32_t *)(comp[i] + 0x984) = 0x1ffff;
}
#define E(i) ((uint64_t)ents[i])
int main(void) {
    base = mmap(NULL, 0xe700000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
    assert(base != MAP_FAILED); (void)ucomp;
    memcpy(base + CAVE_RVA, CAVE_CODE, sizeof CAVE_CODE);
    /* the hooked game function: jump to the cave, then (after the six moved bytes) return the argument it was given */
    int32_t rel = CAVE_RVA - (HOOK_RVA + 5);
    uint8_t hook[13] = {0xe9, 0, 0, 0, 0, 0x90, 0x41, 0x5f, 0x5d, 0x48, 0x89, 0xf8, 0xc3};
    memcpy(hook + 1, &rel, 4); memcpy(base + HOOK_RVA, hook, sizeof hook);
    thunk(FN_LOCK, f_lock); thunk(FN_UNLOCK, f_unlock); thunk(FN_TYPE_COMP, f_comp); thunk(FN_PLAYER_COMP, f_comp);
    thunk(FN_TASK_COMP, f_comp); thunk(FN_APPEAR_COMP, f_comp); thunk(FN_VEHICLE_COMP, f_comp);
    thunk(FN_REFERENCE, f_ref); thunk(FN_RESOLVE, f_resolve); thunk(FN_CHANGE, f_change); thunk(FN_SET_COORDS, f_move);
    assert(!mprotect(base, 0x8ecc000, PROT_READ | PROT_EXEC));
    uint64_t (*ped_id)(uint64_t) = (void *)(base + HOOK_RVA);
    volatile State *s = (volatile State *)(base + D_STATE);
    volatile uint32_t *pad = (volatile uint32_t *)(base + D_PAD);
#define FRAME(p) do { *pad = (p); assert(ped_id(0xabcdef) == 0xabcdef); assert(ped_id(0x55) == 0x55); assert(locks == unlocks); } while (0)
    ped(2, 0, 0, 3);                /* the player */
    ped(3, 2, 0, 3); *(uint32_t *)(comp[3] + 0x984) = 5;            /* nearest, but in a vehicle */
    ped(4, 5, 0, 3); ped(5, 10, 0, 3); ped(6, 0, 4, 3); ped(7, 1, 0, 2);   /* 6 = 128 m away, 7 = not a ped */
    ped(8, 3, 0, 3); ctl[8] = 0;    /* free slot */
    *(uint64_t *)(base + D_PLAYER) = E(2); *(void **)(base + D_POOL) = &pool;

    FRAME(0x1200); assert(!changes && !s->calls);                   /* no magic: the cave does nothing */
    s->magic = STATE_MAGIC;
    FRAME(0); assert(!changes && s->calls == 2);
    FRAME(0x1000); FRAME(0); assert(!changes);                      /* D-pad Up without L3 */
    FRAME(0x200); FRAME(0x1200);
    assert(changes == 1 && s->seq == 1 && s->status == ST_SWITCHED && last_arg == E(4) && s->orig == E(2) && s->near == 3 && !moves);
    FRAME(0x1200); assert(changes == 1 && s->seq == 1);             /* held: once only */
    FRAME(0x200); FRAME(0x4200);
    assert(changes == 2 && s->status == ST_BACK && last_arg == E(2) && *(uint64_t *)(base + D_PLAYER) == E(2));
    assert(moves == 1 && moved[0] == 6.0f && moved[1] == 0.0f && moved[2] == 0.0f);   /* beside the ped at x = 5 */
    FRAME(0x200); FRAME(0x4200); assert(changes == 2 && s->status == ST_ALREADY);
    ctl[4] = ctl[5] = ctl[3] = 0; FRAME(0x200); FRAME(0x1200);
    assert(changes == 2 && s->status == ST_NOBODY && s->near == 0);
    ped(3, 2, 0, 3); *(uint32_t *)(comp[3] + 0x984) = 5; FRAME(0x200); FRAME(0x1200);
    assert(changes == 2 && s->status == ST_NOBODY && s->near == 1 && s->detail == 6);
    ped(4, 40, -1, 3); FRAME(0x200); FRAME(0x1200);                 /* 40 - 32 = 8 m: sectors are added */
    assert(changes == 3 && last_arg == E(4) && s->orig == E(2));
    /* the story is now playing the other character (Lucia, slot 9): going back must return to her, not to Jason */
    FRAME(0x200); FRAME(0x4200); assert(changes == 4 && last_arg == E(2));
    ped(9, 6, 0, 3); *(uint64_t *)(base + D_PLAYER) = E(9);
    FRAME(0x200); FRAME(0x1200); assert(changes == 5 && s->status == ST_SWITCHED && s->orig == E(9));
    FRAME(0x200); FRAME(0x4200); assert(changes == 6 && s->status == ST_BACK && last_arg == E(9));
    FRAME(0x200); FRAME(0x1200); assert(changes == 7 && s->orig == E(9));
    ctl[9] = 0; ctl[2] = 0; FRAME(0x200); FRAME(0x4200); assert(changes == 7 && s->status == ST_ORIGINAL_GONE);
    *(uint64_t *)(base + D_PLAYER) = 0; FRAME(0x200); FRAME(0x1200); assert(changes == 7 && s->status == ST_NO_PLAYER);
    printf("all cave tests passed (%d switches, %d lock pairs)\n", changes, locks);
    return 0;
}
