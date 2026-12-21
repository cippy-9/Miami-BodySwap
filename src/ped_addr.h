/* made by gen_ped.py */
#include <stdint.h>
#define CAVE_RVA 0x8eca400
#define HOOK_RVA 0x6b98eb0
#define CAVE_STR "0x8eca400"
#define HOOK_BACK_STR "0x6b98eb6"
#define FN_LOCK 0x1040u
#define FN_UNLOCK 0xff0u
#define FN_TYPE_COMP 0x13740u
#define FN_PLAYER_COMP 0x10520u
#define FN_TASK_COMP 0x64cbd0u
#define FN_APPEAR_COMP 0x5b6f0u
#define FN_VEHICLE_COMP 0x10480u
#define FN_REFERENCE 0x740400u
#define FN_RESOLVE 0x5c6ca0u
#define FN_CHANGE 0x6b99480u
#define FN_SET_COORDS 0x6a96a20u
#define D_PLAYER 0xdbf8000u
#define D_POOL 0xdc092b0u
#define D_LOCK 0xe5d3610u
#define D_PAD 0xdf7fce0u
#define D_STATE 0xe6e1e00u
#define STATE_MAGIC 0x50454431u
enum { ST_NONE, ST_SWITCHED, ST_BACK, ST_NOBODY, ST_NO_PLAYER, ST_BAD_POOL, ST_NO_ORIGINAL, ST_ORIGINAL_GONE, ST_ALREADY, ST_UNFIT, ST_BAD_REFERENCE, ST_REJECTED, ST_CALLING };
typedef struct { uint32_t magic, busy, calls, pad, seq, status, detail, near, orig_handle, spare; uint64_t orig, mine; } State;
