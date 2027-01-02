#include "job.h"
#include <stdlib.h>

struct Job { Job *next; Slot *slot; void *fiber; Work work; void *with; bool over, halted, done; double until; };

static Job *jobs;
static Call *calls;
static void *loop;
static UINT_PTR timer;

double wf_now(void) {
    static LARGE_INTEGER per;
    LARGE_INTEGER now;
    if (!per.QuadPart) QueryPerformanceFrequency(&per);
    QueryPerformanceCounter(&now);
    return (double)now.QuadPart / (double)per.QuadPart;
}

static void CALLBACK body(void *arg) {
    Job *j = arg;
    j->work(j, j->slot, j->with);
    j->done = true;
    SwitchToFiber(loop);
}

static bool in_job(void) { return loop && GetCurrentFiber() != loop; }

static void clear(Job *j) {
    for (Job **at = &jobs; *at; at = &(*at)->next) if (*at == j) { *at = j->next; break; }
    DeleteFiber(j->fiber);
    free(j->with);
    free(j);
    if (!jobs && timer) { KillTimer(NULL, timer); timer = 0; }
}

// Only from the loop of the app. What comes while another job runs is seen at the next tick.
static void go_on(Job *j) {
    if (in_job()) { j->until = 0; return; }
    SwitchToFiber(j->fiber);
    if (j->done) clear(j);
}

static void CALLBACK tick(HWND hwnd, UINT m, UINT_PTR id, DWORD t) {
    (void)hwnd; (void)m; (void)id; (void)t;
    if (in_job()) return;
    double now = wf_now();
    for (Job *j = jobs, *next; j; j = next) { next = j->next; if (now >= j->until) go_on(j); }
}

bool wf_job(Slot *s, Work f, void *with) {
    enum { TICK = 10 };
    if (!loop) loop = IsThreadAFiber() ? GetCurrentFiber() : ConvertThreadToFiberEx(NULL, FIBER_FLAG_FLOAT_SWITCH);
    Job *j = loop && !s->dead ? calloc(1, sizeof *j) : NULL;
    if (j) j->fiber = CreateFiberEx(0, 0, FIBER_FLAG_FLOAT_SWITCH, body, j);
    if (!j || !j->fiber) { free(j); free(with); return false; }
    j->slot = s; j->work = f; j->with = with;
    Job **at = &jobs;
    while (*at) at = &(*at)->next;
    *at = j;
    if (!timer) timer = SetTimer(NULL, 0, TICK, tick);
    go_on(j);
    return true;
}

void wf_end_jobs(Slot *s) {
    for (Job *j = jobs, *next; j; j = next) {
        next = j->next;
        if (j->slot != s) continue;
        j->over = true;
        go_on(j);
    }
}

static bool ends(const Job *j) { return j->over || j->halted; }
bool wf_goes_on(const Job *j) { return !ends(j); }
void wf_halt(Job *j, bool on) { j->halted = on; j->until = 0; }

static void rest(Job *j, double until) {
    if (ends(j)) return;
    j->until = until;
    SwitchToFiber(loop);
}

bool wf_pause(Job *j, double seconds) {
    for (double until = wf_now() + seconds; !ends(j) && wf_now() < until;) rest(j, until);
    return !ends(j);
}

static void answered(Slot *s, void *result, void *json, uint32_t n) {
    (void)s;
    Call *c = calls;
    while (c && c->n != n) c = c->next;
    if (!c) return;
    c->came = true;
    if (SUCCEEDED((HRESULT)(intptr_t)result) && json) c->json = wf_copy(json);
    go_on(c->job);
}

void wf_send(Job *j, Call *c, const wchar_t *session, const wchar_t *name, const wchar_t *with) {
    static uint32_t count;
    *c = (Call){ calls, j, ++count, false, NULL };
    calls = c;
    if (ends(j) || !j->slot->view || !with) c->came = true;
    else wf_tool(j->slot, session, name, with, answered, c->n);
}

static bool all_came(const Call *all, int count) { for (int i = 0; i < count; i++) if (!all[i].came) return false; return true; }

bool wf_wait_for(Job *j, Call *all, int count, double until) {
    while (!ends(j) && !all_came(all, count) && wf_now() < until) rest(j, until);
    return !ends(j) && all_came(all, count);
}

void wf_forget_call(Call *c) {
    for (Call **at = &calls; *at; at = &(*at)->next) if (*at == c) { *at = c->next; break; }
    free(c->json);
    c->json = NULL;
}
