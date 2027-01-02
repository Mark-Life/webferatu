// A browser process ends with its last page, and a new one can take 5 seconds to start. So in an app an empty page holds it for some seconds more.
#include "win.h"
#include <stdio.h>

enum { HOLDS = 10000 };
static void *kept[KINDS], *from[KINDS];
static bool asked[KINDS];
static UINT_PTR timer;
static ULONGLONG until[KINDS];

static void let_go(int kind) {
    if (kept[kind]) wf_close_controller(kept[kind]);
    RELEASE(kept[kind]);
    RELEASE(from[kind]);
}

static void CALLBACK look(HWND hwnd, UINT m, UINT_PTR id, DWORD t) {
    (void)hwnd; (void)m; (void)id; (void)t;
    bool some = false;
    for (int k = 0; k < KINDS; k++) { if (kept[k] && GetTickCount64() >= until[k]) let_go(k); some = some || kept[k] || asked[k]; }
    if (!some) { KillTimer(NULL, timer); timer = 0; }
}

void wf_kept(Slot *s, void *result, void *composition, uint32_t kind) {
    (void)s;
    asked[kind] = false;
    if (FAILED((HRESULT)(intptr_t)result) || !composition) return;
    CALL(composition, 1, (void *));
    kept[kind] = composition;
}

void wf_keep(int kind, void *environment, HWND parent) {
    if (!environment || !parent) return;
    until[kind] = GetTickCount64() + HOLDS;
    // That of a browser that is gone holds nothing.
    if (from[kind] != environment) let_go(kind);
    if (kept[kind] || asked[kind]) return;
    void *w = wf_when(0, wf_kept, (uint32_t)kind);
    asked[kind] = w && SUCCEEDED(wf_make(environment, parent, 0, w));
    RELEASE(w);
    if (!asked[kind]) return;
    CALL(environment, 1, (void *));
    from[kind] = environment;
    if (!timer) timer = SetTimer(NULL, 0, 1000, look);
}
