#ifdef __3DS__
// Замер на консоли: шаг гонки GT4 (водители + физика) для 1, 3 и 6 машин и расход памяти. Картинки нет.
// Читает sdmc:/3ds/gt4bench/gt4.spr (делает pack.py из своего образа), пишет sdmc:/3ds/gt4bench/result-*.txt.
#include "headless.h"
#include "gt4r/disc/disc.h"
#include <3ds.h>
#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <malloc.h>
#include <sys/stat.h>
extern "C" { u32 __stacksize__ = 1024 * 1024; }
extern int g_missing_blocks;
#if GT4_HWFLOAT
#define MODE "hw"
#else
#define MODE "exact"
#endif
static FILE* g_out;
static uint64_t now_us() { return uint64_t(double(svcGetSystemTick()) / CPU_TICKS_PER_USEC); }
static void say(const char* f, ...) {
    va_list a;
    va_start(a, f); vprintf(f, a); va_end(a);
    if (g_out) { va_start(a, f); vfprintf(g_out, f, a); va_end(a); fflush(g_out); }
    gfxFlushBuffers(); gfxSwapBuffers();
}
static unsigned kb_used() { return unsigned(mallinfo().uordblks) / 1024; }
static uint32_t at(std::vector<uint32_t> v, double q) { std::sort(v.begin(), v.end()); return v.empty() ? 0 : v[std::min(v.size() - 1, size_t(double(v.size()) * q))]; }
int main() {
    gfxInitDefault();
    gfxSetDoubleBuffering(GFX_TOP, false);
    consoleInit(GFX_TOP, nullptr);
    osSetSpeedupEnable(true);
    aptSetSleepAllowed(false);
    mkdir("sdmc:/3ds/gt4bench", 0777);
    g_out = fopen("sdmc:/3ds/gt4bench/result-" MODE ".txt", "w");
    freopen("sdmc:/3ds/gt4bench/log-" MODE ".txt", "w", stderr);
    bool n3ds = false;
    APT_CheckNew3DS(&n3ds);
    extern u32 __ctru_heap_size, __ctru_linear_heap_size;
    say("GT4 headless, float: " MODE "\nNew 3DS: %d, heap %lu KB, linear %lu KB\n", n3ds, (unsigned long)(__ctru_heap_size / 1024), (unsigned long)(__ctru_linear_heap_size / 1024));
    try {
        uint64_t t = now_us();
        auto disc = gt4r::Disc::open("sdmc:/3ds/gt4bench/gt4.spr");
        say("disc: %.1f s, %u KB, digest %s\n", double(now_us() - t) / 1e6, kb_used(), disc->info().digest.c_str());
        for (int n : {1, 3, 6}) {
            if (!aptMainLoop()) break;
            head::RaceSpec s;
            s.course = GT4_COURSE, s.cars.assign(head::kCars.begin(), head::kCars.begin() + n), s.steps = GT4_STEPS;
            say("%d car(s)...", n);
            t = now_us();
            const head::RaceResult r = head::race(*disc, s, false, now_us);
            double sum = 0;
            for (uint32_t u : r.step_us) sum += u;
            const double mean = sum / double(std::max<size_t>(1, r.step_us.size()));
            say("\r%d car(s): mean %.2f ms, half %.2f, 95%% %.2f, max %.2f\n   load %.1f s, heap top %u KB, hash %016llx\n", n, mean / 1000, at(r.step_us, .5) / 1000.0, at(r.step_us, .95) / 1000.0,
                at(r.step_us, 1) / 1000.0, (double(now_us() - t) - sum) / 1e6, unsigned(mallinfo().arena) / 1024, (unsigned long long)r.hash);
        }
        say("missing blocks: %d\n", g_missing_blocks);
    } catch (const std::exception& e) { say("\nERROR: %s (missing blocks %d)\n", e.what(), g_missing_blocks); }
    say("DONE. START - exit\n");
    if (g_out) fclose(g_out), g_out = nullptr;
    fflush(stderr);
    while (aptMainLoop()) { hidScanInput(); if (hidKeysDown() & KEY_START) break; gspWaitForVBlank(); }
    gfxExit();
    return 0;
}
#endif
