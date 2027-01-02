// The processes of WebKit that load from the web: one for each store. WebKit tells nobody when one ends, and a download then waits for ever.
#define _GNU_SOURCE
#include "panel.h"
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

enum { MOST = 64, KNOWN = 256 };
// Those that have, or had, a store.
static pid_t known[KNOWN];
static unsigned count;

static bool is_net(pid_t pid) {
    char at[40], line[200] = "", name[20] = "", state = 'Z'; int up = 0;
    snprintf(at, sizeof at, "/proc/%d/stat", (int)pid);
    FILE *s = pid > 0 ? fopen(at, "re") : NULL;
    if (!s) return false;
    if (fgets(line, sizeof line, s)) sscanf(line, "%*d (%15[^)]) %c %d", name, &state, &up);
    fclose(s);
    return up == getpid() && state != 'Z' && !strcmp(name, "WebKitNetworkPr");
}

static bool is_known(pid_t pid) { for (unsigned i = 0; i < KNOWN; i++) if (known[i] == pid) return true; return false; }

// A number that WebKit gives to each of its processes, one after the other.
static unsigned number_of(pid_t pid) {
    char at[40], line[4200] = "";
    snprintf(at, sizeof at, "/proc/%d/cmdline", (int)pid);
    FILE *s = fopen(at, "re");
    size_t len = s ? fread(line, 1, sizeof line - 1, s) : 0;
    if (s) fclose(s);
    size_t name = strlen(line) + 1;
    return name < len ? (unsigned)strtoul(line + name, NULL, 10) : 0;
}

typedef struct { unsigned number; pid_t pid; } Net;
static int by_number(const void *a, const void *b) { unsigned x = ((const Net *)a)->number, y = ((const Net *)b)->number; return (x > y) - (x < y); }
static int by_birth(const void *a, const void *b) { unsigned x = (*(Store *const *)a)->born, y = (*(Store *const *)b)->born; return (x > y) - (x < y); }

// In the order in which they came. It is not sure when there are not as many of the one as of the other, or when one of some stores starts its process again. Then nothing is said.
void wf_find_nets(void) {
    Store *wait[MOST]; Net nets[MOST];
    size_t stores = 0, found = 0;
    bool again = false;
    for (Store *s = wf_stores(); s; s = s->next) {
        if (s->net && !is_net(s->net)) s->net = 0, s->again = true;
        if (s->context && !s->net && stores < MOST) { wait[stores++] = s; again |= s->again; }
    }
    DIR *all = stores ? opendir("/proc") : NULL;
    for (struct dirent *e; all && (e = readdir(all));) {
        pid_t pid = atoi(e->d_name);
        if (pid > 0 && found < MOST && !is_known(pid) && is_net(pid)) nets[found++] = (Net){ number_of(pid), pid };
    }
    if (all) closedir(all);
    if (!stores || stores != found || (again && stores > 1)) return;
    qsort(wait, stores, sizeof *wait, by_birth);
    qsort(nets, found, sizeof *nets, by_number);
    for (size_t i = 0; i < stores; i++) { if (!nets[i].number) return; wait[i]->net = known[count++ % KNOWN] = nets[i].pid; }
}

bool wf_net_lost(pid_t net) { return net && !is_net(net); }
