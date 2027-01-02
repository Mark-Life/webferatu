// What a chat costs: this program and all processes that WebKit runs for it.
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <libproc.h>
#include <mach/mach_time.h>
#include <pthread.h>
#include <unistd.h>

static uint64_t born(pid_t p) { struct proc_bsdinfo b; return proc_pidinfo(p, PROC_PIDTBSDINFO, 0, &b, sizeof b) == sizeof b ? b.pbi_start_tvsec * 1000000 + b.pbi_start_tvusec : 0; }

typedef struct { int pages; double megabytes, app, seconds; } Cost;

Cost check_cost(void) {
    static pid_t (*owner)(pid_t); static mach_timebase_info_data_t base;
    if (!owner) { owner = dlsym(RTLD_DEFAULT, "responsibility_get_pid_responsible_for_pid"); mach_timebase_info(&base); }
    pid_t all[8192]; int n = proc_listallpids(all, sizeof all); Cost c = {0};
    // macOS counts them to the same program that it counts this one to, and they are younger.
    for (int i = 0; i < n; i++) {
        char path[PROC_PIDPATHINFO_MAXSIZE] = ""; struct rusage_info_v4 u;
        bool app = all[i] == getpid();
        if (!app && (!owner || owner(all[i]) != owner(getpid()) || born(all[i]) < born(getpid()) || proc_pidpath(all[i], path, sizeof path) <= 0 || !strstr(path, "WebKit"))) continue;
        if (proc_pid_rusage(all[i], RUSAGE_INFO_V4, (rusage_info_t *)&u)) continue;
        double mb = (double)u.ri_phys_footprint / (1 << 20);
        c.pages += strstr(path, "WebContent") != NULL; c.megabytes += mb; c.seconds += (double)(u.ri_user_time + u.ri_system_time) * base.numer / base.denom / 1e9;
        if (app) c.app = mb;
    }
    return c;
}

static _Atomic uint32_t most[2];
static void *measure(void *_) {
    for (;;) @autoreleasepool {
        Cost c = check_cost();
        if (c.app > most[0]) most[0] = (uint32_t)c.app;
        if (c.megabytes > most[1]) most[1] = (uint32_t)c.megabytes;
        if (c.megabytes > 2000) { fprintf(stderr, "WRONG  more than 2 GB: the app %.0f MB, all %.0f MB\n", c.app, c.megabytes); _exit(77); }
        usleep(50000);
    }
}
void check_measure(void) {
    static pthread_t t;
    most[0] = most[1] = 0;
    if (!t) pthread_create(&t, NULL, measure, NULL);
}
uint32_t check_most(uint32_t all) { return most[all != 0]; }
