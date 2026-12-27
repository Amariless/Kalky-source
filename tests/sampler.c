// A sampling profiler for flame graphs, loaded with LD_PRELOAD. Never packaged.
//   gcc -O2 -shared -fPIC -o sampler.so tests/sampler.c
//   SAMPLE=out.txt LD_PRELOAD=./sampler.so kalky     (from the first instruction)
//   bench switches it on around each action: sampler_on, sampler_off.
// Then: tests/flame.py out.txt out.svg "title"
#define _GNU_SOURCE
#include <execinfo.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <unistd.h>

enum { Most = 60000, Deep = 90 };
static void *(*stacks)[Deep];
static int depths[Most], count;

static void take(int s)
{
    (void)s;
    const int i = __atomic_fetch_add(&count, 1, __ATOMIC_RELAXED);
    if (i < Most) depths[i] = backtrace(stacks[i], Deep);
}
static void timer(int us)
{
    struct itimerval t = {{0, us}, {0, us}};
    setitimer(ITIMER_PROF, &t, NULL);
}
void sampler_on(void) { if (stacks) timer(1000); }
void sampler_off(void) { if (stacks) timer(0); }

static void save(void)
{
    const char *path = getenv("SAMPLE");
    if (!stacks || !path) return;
    timer(0);
    FILE *o = fopen(path, "w"), *m = fopen("/proc/self/maps", "r");
    char line[4096];
    while (m && fgets(line, sizeof line, m)) if (strstr(line, " r-xp ") || strstr(line, " r--p ")) fprintf(o, "map %s", line);
    for (int i = 0; i < count && i < Most; ++i) {
        for (int k = 2; k < depths[i]; ++k) fprintf(o, "%p ", stacks[i][k]);
        fputc('\n', o);
    }
    fclose(o);
    stacks = NULL;
}
static void end(int s) { (void)s; save(); _exit(0); }

__attribute__((constructor)) static void begin(void)
{
    if (!getenv("SAMPLE")) return;
    void *warm[4];
    backtrace(warm, 4); // loads the unwinder now, not inside the signal
    stacks = malloc(sizeof(*stacks) * Most);
    struct sigaction a = {.sa_handler = take, .sa_flags = SA_RESTART};
    sigaction(SIGPROF, &a, NULL);
    signal(SIGTERM, end);
    atexit(save);
    if (!getenv("SAMPLE_LATER")) timer(1000);
}
