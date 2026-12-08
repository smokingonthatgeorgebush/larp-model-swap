// SPDX-License-Identifier: GPL-3.0-or-later
/* Character model swap add-on for larp (title build 1.0.2.1, Xbox Series).
 * Model A uses another main character's model; model B uses a background character's model.
 * Memory only: no game file is read from disk or modified.
 * Entry-redirect idea from earlier console patches by ZiZc3 and menxbuka. */
#include <windows.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>

#define SOURCE_A 0x6B13B6B43F959856ULL
#define TARGET 0xFBF1DAE41545B75DULL
#define SOURCE_B 0x95460BFDB3907738ULL
#define STAND_IN 0xE4E40736E366D491ULL   /* an ordinary background character model */

/* hash -> model id lookup, used to recognise the title and its build */
static const uint8_t SIG[] = {0x44,0x8b,0x15,0xb4,0x64,0x61,0x07,0x4d,0x85,0xd2,0x74,0x3f};
#define SIG_RVA     0x00bf819
#define MAP_COUNT   0x76d5cd4
#define MAP_BUCKETS 0x76d5cd8
/* model info pool: slot pointers, slot size, "slot in use" bits */
#define TABLE_PTR   0x76d5c98
#define TABLE_STEP  0x76d5ca0
#define VALID_PTR   0x76d5cc0

static char log_path[MAX_PATH];
static void note(const char *fmt, ...) {
    FILE *f = fopen(log_path, "a");
    if (!f) return;
    va_list a; va_start(a, fmt); vfprintf(f, fmt, a); va_end(a);
    fputc('\n', f); fclose(f);
}

/* never fault on a bad pointer */
static int rd(uint64_t at, void *out, size_t n) {
    SIZE_T got = 0;
    return at && ReadProcessMemory(GetCurrentProcess(), (void *)at, out, n, &got) && got == n;
}
static int wr(uint64_t at, const void *in, size_t n) {
    SIZE_T got = 0;
    return WriteProcessMemory(GetCurrentProcess(), (void *)at, in, n, &got) && got == n;
}

static uint64_t find_title(void) {
    MEMORY_BASIC_INFORMATION m;
    static uint8_t buf[0x10000 + sizeof SIG];
    for (uint8_t *p = 0; VirtualQuery(p, &m, sizeof m); p = (uint8_t *)m.BaseAddress + m.RegionSize) {
        if (m.State != MEM_COMMIT || (m.Protect & PAGE_GUARD) ||
            !(m.Protect & (PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)))
            continue;
        uint64_t start = (uint64_t)m.BaseAddress, end = start + m.RegionSize;
        for (uint64_t at = start; at < end; at += 0x10000) {
            size_t n = end - at < sizeof buf ? end - at : sizeof buf;
            if (n < sizeof SIG || !rd(at, buf, n)) continue;
            for (size_t i = 0; i + sizeof SIG <= n; i++)
                if (buf[i] == SIG[0] && !memcmp(buf + i, SIG, sizeof SIG))
                    return at + i - SIG_RVA;
        }
    }
    return 0;
}

/* address of the 4-byte model id stored for a name hash, or 0 */
static uint64_t entry(uint64_t base, uint64_t hash) {
    uint32_t count, used; uint64_t keys, vals, key;
    if (!rd(base + MAP_COUNT, &count, 4) || !count || count > 0x100000) return 0;
    uint64_t b = base + MAP_BUCKETS + (hash % count) * 0x58;
    if (!rd(b + 4, &used, 4) || !used || used > 0x10000) return 0;
    if (!rd(b + 8, &keys, 8) || !rd(b + 0x18, &vals, 8)) return 0;
    for (uint32_t i = 0; i < used; i++)
        if (rd(keys + i * 8ULL, &key, 8) && key == hash) return vals + i * 4ULL;
    return 0;
}

static uint64_t model_info(uint64_t base, uint32_t id) {
    uint32_t idx = id & 0x3fffff, step; uint64_t table, valid, info; uint8_t bits;
    if (idx == 0x3fffff) return 0;
    if (!rd(base + VALID_PTR, &valid, 8) || !rd(valid + idx / 8, &bits, 1) || !(bits & (1 << (idx & 7)))) return 0;
    if (!rd(base + TABLE_PTR, &table, 8) || !rd(base + TABLE_STEP, &step, 4)) return 0;
    if (!rd(table + (uint64_t)step * idx, &info, 8)) return 0;
    return info;
}

static DWORD WINAPI run(void *unused) {
    uint64_t base = 0;
    note("swap: waiting for the game");
    while (!(base = find_title())) Sleep(1000);
    note("swap: game found at %llx", (unsigned long long)base);
    int warned_layout = 0, warned_info = 0, told_b = 0;
    DWORD began = GetTickCount();
    for (;; Sleep(50)) {
        uint64_t et = entry(base, TARGET), ea = entry(base, SOURCE_A), eb = entry(base, SOURCE_B);
        uint32_t tid, cur; uint64_t info, name;
        if (!et || !rd(et, &tid, 4)) continue;
        if (!(info = model_info(base, tid)) || !rd(info + 0x60, &name, 8)) {
            if (ea && !warned_info++) note("swap: no model info for target model id %08x yet", tid);
            continue;
        }
        if (name != TARGET && name != SOURCE_A) {
            if (!warned_layout++) note("swap: unexpected model layout (%llx), doing nothing", (unsigned long long)name);
            continue;
        }
        if (ea && rd(ea, &cur, 4) && cur != tid) {
            /* target model's model keeps its own name: relabelling it "model A" (as the PS5
             * patch does) may be what makes the game dress it in her look. */
            if (wr(ea, &tid, 4)) note("swap: model A -> target model (%08x -> %08x)", cur, tid);
        }
        /* Model B gets a background character's model, relabelled as B so that mission
         * checks of the model still match. (Pointing B at the target left a mission stuck.) */
        uint64_t se = entry(base, STAND_IN), sinfo, sname, label = SOURCE_B;
        uint32_t sid;
        if (eb && se && rd(se, &sid, 4) && rd(eb, &cur, 4) && cur != sid &&
            (sinfo = model_info(base, sid)) && rd(sinfo + 0x60, &sname, 8) && (sname == STAND_IN || sname == SOURCE_B) &&
            wr(sinfo + 0x60, &label, 8) && wr(eb, &sid, 4))
            note("swap: model B -> stand-in, labelled B (%08x -> %08x)", cur, sid);
        if (!told_b && !eb && GetTickCount() - began > 180000) {
            told_b = 1; note("swap: no model B model entry yet (model A entry %s)", ea ? "found" : "missing");
        }
    }
    return 0;
}

BOOL WINAPI DllMain(HINSTANCE h, DWORD why, LPVOID r) {
    if (why == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(h);
        GetModuleFileNameA(h, log_path, MAX_PATH - 4);
        char *dot = strrchr(log_path, '.');
        if (dot) strcpy(dot, ".log");
        DeleteFileA(log_path);
        CloseHandle(CreateThread(0, 0, run, 0, 0, 0));
    }
    return TRUE;
}
