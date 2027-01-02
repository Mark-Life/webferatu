// A browser process that stands still. Some calls into WebView2 send a message to a window of that process and wait for good, and our loop with them.
// So its window is asked first, with an end to the waiting. It can still stop right after that: then a clock outside of our loop ends it.
#include "panel.h"
#include <stdio.h>

enum { ANSWERS_IN = 100, ASKED_AGAIN = 1000, LONGEST_CALL = 5000, LIMIT = 20 };
static UINT32 processes[BROWSERS];
static ULONGLONG silent[BROWSERS];
static UINT_PTR timer;

typedef struct { DWORD process; HWND window; } Its;

static BOOL CALLBACK its(HWND h, LPARAM at) {
    Its *i = (Its *)at;
    DWORD process = 0;
    wchar_t name[8] = L"";
    GetWindowThreadProcessId(h, &process);
    if (process != i->process || !GetClassNameW(h, name, 8) || wcsncmp(name, L"Chrome_", 7)) return TRUE;
    i->window = h;
    return FALSE;
}

static HWND window_of(Slot *s) {
    Its i = { processes[wf_browser(s)], NULL };
    if (!i.process) return NULL;
    EnumChildWindows(s->in->hwnd, its, (LPARAM)&i);
    if (!i.window) EnumWindows(its, (LPARAM)&i);
    for (HWND h = NULL; !i.window && (h = FindWindowExW(HWND_MESSAGE, h, NULL, NULL));) its(h, (LPARAM)&i);
    return i.window;
}

void wf_know_process(Slot *s) {
    enum { VIEW_BROWSER = 37 };
    int b = wf_browser(s);
    CALL(s->view, VIEW_BROWSER, (void *, UINT32 *), &s->process);
    if (s->process) { processes[b] = s->process; silent[b] = 0; }
}

bool wf_answers(Slot *s) {
    int b = wf_browser(s);
    ULONGLONG now = GetTickCount64();
    if (silent[b] && now - silent[b] < ASKED_AGAIN) return false;
    HWND h = window_of(s);
    DWORD_PTR nothing;
    bool yes = !h || SendMessageTimeoutW(h, WM_NULL, 0, 0, SMTO_ABORTIFHUNG, ANSWERS_IN, &nothing) || !IsWindow(h);
    silent[b] = yes ? 0 : GetTickCount64();
    return yes;
}

static void end_browser(Slot *s) {
    enum { GONE_IN = 1000 };
    HANDLE p = OpenProcess(PROCESS_TERMINATE | SYNCHRONIZE, FALSE, processes[wf_browser(s)]);
    if (!p) return;
    TerminateProcess(p, 1);
    WaitForSingleObject(p, GONE_IN);
    CloseHandle(p);
    silent[wf_browser(s)] = 0;
}

static void CALLBACK too_long(void *process, BOOLEAN fired) {
    (void)fired;
    HANDLE p = OpenProcess(PROCESS_TERMINATE, FALSE, (DWORD)(uintptr_t)process);
    if (!p) return;
    TerminateProcess(p, 1);
    CloseHandle(p);
}

HANDLE wf_begins_call(Slot *s) {
    HANDLE clock = NULL;
    if (s->process) CreateTimerQueueTimer(&clock, NULL, too_long, (void *)(uintptr_t)s->process, LONGEST_CALL, 0, WT_EXECUTEONLYONCE);
    return clock;
}

void wf_ends_call(HANDLE clock) { if (clock) DeleteTimerQueueTimer(NULL, clock, INVALID_HANDLE_VALUE); }

static void gives_up(Slot *s) {
    // A browser can be busy once.
    enum { SURE = 400, IN_A_ROW = 3 };
    Panel *p = s->panel;
    DWORD_PTR nothing;
    HWND h = window_of(s);
    // Without a window, a load that has not begun in all this time says it.
    bool still = h ? !SendMessageTimeoutW(h, WM_NULL, 0, 0, SMTO_ABORTIFHUNG, SURE, &nothing) && IsWindow(h) : p->expects > 0;
    p->stands = still ? p->stands + 1 : 0;
    // What it was asked for has not begun, so it is looked at again.
    if (p->open && !still) { p->waits = p->expects ? 1 : 0; return; }
    if (p->waits <= LIMIT) return;
    p->waits = 0;
    wf_line(s, "error", "webferatu: the browser gave no answer for 20 seconds");
    // Each page in it hears that it has ended.
    if (p->stands >= IN_A_ROW) end_browser(s);
    if (!p->open) wf_panel_gives_up(s);
}

static void CALLBACK look(HWND hwnd, UINT m, UINT_PTR id, DWORD t) {
    (void)hwnd; (void)m; (void)id; (void)t;
    uint64_t lives[256];
    int count = 0;
    for (Slot *s = wf_slots(); s && count < 256; s = s->next) if (s->owes || (s->panel && s->panel->waits)) lives[count++] = s->life;
    if (!count) { KillTimer(NULL, timer); timer = 0; }
    for (int i = 0; i < count; i++) {
        Slot *s = wf_living(lives[i]);
        if (s && s->owes) wf_stand_again(s);
        s = wf_living(lives[i]);
        // Turns are counted, not time: a computer that slept is not a silent browser. A question holds the page.
        if (s && s->panel && s->panel->waits && !s->panel->questions && ++s->panel->waits > LIMIT - 2) gives_up(s);
    }
}

void wf_look_again(void) { if (!timer) timer = SetTimer(NULL, 0, 1000, look); }

void wf_waits(Slot *s) { s->panel->waits = 1; s->panel->stands = 0; wf_look_again(); }
