/* vi-ped: test payload for GTA VI 01.003.001 (PPSA01547 or PPSA38500, same executable). Send it while the game is running with a save loaded.
   It adds L3 + D-pad Up (become the nearest ped) and L3 + D-pad Down (back to the story character), then reports
   each try as a notification and in /data/vi-lite/ped.log. Closing the game removes it. */
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/sysctl.h>
#include <sys/types.h>
#include <sys/user.h>
#include <ps5/kernel.h>
#include "ped_addr.h"
#include "ped_cave.h"
typedef struct { char pad[45]; char msg[3075]; } notify_t;
int sceKernelSendNotificationRequest(int, notify_t *, size_t, int);
int sceKernelGetAppInfo(pid_t pid, void *info);
static void notify(const char *m) {
    notify_t n; memset(&n, 0, sizeof n); snprintf(n.msg, sizeof n.msg, "Ped: %s", m);
    sceKernelSendNotificationRequest(0, &n, sizeof n, 0);
}
#include "proc.h"
static FILE *L;
static void lg(const char *fmt, ...) {
    va_list a; va_start(a, fmt); vfprintf(L, fmt, a); va_end(a); fputc('\n', L); fflush(L);
}
static int stop(const char *why) { lg("stopped: %s", why); notify(why); fclose(L); return 1; }

static const char *TEXT[] = { "?", "switched (L3 + D-pad Down: back)", "back to your character", "nobody usable nearby",
    "no player", "ped list not readable", "not switched yet", "your character is gone", "already yourself",
    "cannot become that one", "reference failed", "the game refused", "switching" };

int main(void) {
    static const uint8_t site[8] = { 0x55, 0x48, 0x89, 0xe5, 0x41, 0x57, 0x41, 0x56 };
    mkdir("/data/vi-lite", 0777);
    L = fopen("/data/vi-lite/ped.log", "w");
    if (!L) return 1;
    int sock = socket(AF_INET, SOCK_DGRAM, 0);                     /* one copy at a time */
    struct sockaddr_in a; memset(&a, 0, sizeof a);
    a.sin_family = AF_INET; a.sin_port = htons(47993); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (sock < 0 || bind(sock, (struct sockaddr *)&a, sizeof a)) return stop("already running");
    pid_t pid = find_gta();
    if (pid <= 0) return stop("GTA VI is not running");
    uint64_t base = eboot_base(pid);
    if (!base || !(g_cr3 = proc_cr3(pid))) return stop("cannot reach the game");

    for (unsigned i = 0; i < sizeof SIGS / sizeof SIGS[0]; i++) {
        uint8_t cur[16];
        if (phys_rw(base + SIGS[i].rva, cur, 16, 0) || memcmp(cur, SIGS[i].b, 16)) {
            lg("%s differs at %x", SIGS[i].name, SIGS[i].rva);
            return stop("wrong game version, nothing changed");
        }
    }
    uint8_t jmp[8], cur[8], cave[sizeof CAVE_CODE], back[sizeof CAVE_CODE];
    int32_t rel = (int32_t)(CAVE_RVA - (HOOK_RVA + 5));
    memcpy(jmp, site, 8); jmp[0] = 0xe9; memcpy(jmp + 1, &rel, 4); jmp[5] = 0x90;
    if (phys_rw(base + HOOK_RVA, cur, 8, 0) || phys_rw(base + CAVE_RVA, cave, sizeof cave, 0)) return stop("cannot read the game");
    int hooked = !memcmp(cur, jmp, 8), empty = 1;
    for (unsigned i = 0; i < sizeof cave; i++) if (cave[i]) empty = 0;
    if (!hooked && memcmp(cur, site, 8)) return stop("another patch is on PLAYER_PED_ID, nothing changed");
    if (hooked && memcmp(cave, CAVE_CODE, sizeof cave)) return stop("an older copy is installed: restart the game");
    if (!hooked && !empty && memcmp(cave, CAVE_CODE, 16)) return stop("code space is in use, nothing changed");

    State st; memset(&st, 0, sizeof st);
    if (phys_rw(base + D_STATE, &st, sizeof st, 0)) return stop("cannot read the game");
    if (!hooked) {
        const uint8_t *z = (const uint8_t *)&st;
        for (unsigned i = 0; i < sizeof st && st.magic != STATE_MAGIC; i++)
            if (z[i]) return stop("data space is in use, nothing changed");
        memset(&st, 0, sizeof st); st.magic = STATE_MAGIC;
        if (phys_rw(base + D_STATE, &st, sizeof st, 1)) return stop("write failed");
        if (phys_rw(base + CAVE_RVA, (void *)CAVE_CODE, sizeof CAVE_CODE, 1) ||
            phys_rw(base + CAVE_RVA, back, sizeof back, 0) || memcmp(back, CAVE_CODE, sizeof back)) return stop("code write failed");
        if (phys_rw(base + HOOK_RVA, jmp, 8, 1) || phys_rw(base + HOOK_RVA, cur, 8, 0) || memcmp(cur, jmp, 8)) return stop("hook write failed");
    }
    lg("installed (base %llx, %s)", (unsigned long long)base, hooked ? "was already in" : "new");
    notify("ready: L3 + D-pad Up to become the nearest person");

    uint32_t seq = st.seq, pad = 0, ticks = 0;
    int gone = 0;
    while (gone < 20) {
        usleep(200000);
        if (phys_rw(base + D_STATE, &st, sizeof st, 0) || st.magic != STATE_MAGIC) { gone++; continue; }
        gone = 0;
        if (++ticks == 50) lg("hook ran %u times in 10 s", st.calls);
        if (ticks % 25 == 0 && find_gta() != pid) break;
        if ((st.pad & 0x200) && st.pad != pad) lg("pad %04x", st.pad);
        pad = st.pad;
        if (st.seq == seq) continue;
        seq = st.seq;
        const char *t = st.status < sizeof TEXT / sizeof TEXT[0] ? TEXT[st.status] : "?";
        lg("try %u: %s (status %u, detail %u, %u people in range, hook calls %u)", seq, t, st.status, st.detail, st.near, st.calls);
        notify(t);
    }
    lg("game closed");
    fclose(L);
    return 0;
}
