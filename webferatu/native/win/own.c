// A browser is of one program only. So a page without end cannot keep another program waiting.
#include "win.h"
#include <stdio.h>
#include <stdlib.h>
#include <wctype.h>

// A folder is taken while a memory with its name exists. The browser holds it too, so nobody starts in one that is ending.
typedef struct { DWORD program, browser; } Owner;
static struct { HANDLE name, process; Owner *owner; UINT32 id; } own[BROWSERS];

// Given up, but pages can still be open in them.
enum { MOST_LEFT = 32 };
static HANDLE left[MOST_LEFT];
static void leave(HANDLE p) {
    for (int i = 0; i < MOST_LEFT; i++) {
        if (left[i] && WaitForSingleObject(left[i], 0) == WAIT_OBJECT_0) { CloseHandle(left[i]); left[i] = NULL; }
        if (!left[i]) { left[i] = p; return; }
    }
    CloseHandle(p);
}

// Else a browser that is busy goes on for a minute without its program. Those of the panels end by themselves, as they still write.
static void end_all(void) {
    for (int b = 0; b < BROWSERS; b++) if (own[b].name && own[b].process) TerminateProcess(own[b].process, 1);
    for (int i = 0; i < MOST_LEFT; i++) if (left[i]) TerminateProcess(left[i], 1);
}

// Of a program that was killed. It still holds the name, so the number is not that of another process.
static bool end_orphan(Owner o) {
    enum { ENDS = 300 };
    wchar_t path[MAX_PATH] = L"";
    DWORD size = MAX_PATH;
    if (!o.program || !o.browser || wf_runs(o.program)) return false;
    HANDLE p = OpenProcess(PROCESS_TERMINATE | PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE, FALSE, o.browser);
    if (!p) return false;
    bool its = QueryFullProcessImageNameW(p, 0, path, &size) && wcsstr(path, L"msedgewebview2.exe");
    bool ended = its && TerminateProcess(p, 1) && WaitForSingleObject(p, ENDS) == WAIT_OBJECT_0;
    CloseHandle(p);
    return ended;
}

static bool take(int browser, const wchar_t *name, Owner *was) {
    HANDLE h = CreateFileMappingW(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, sizeof(Owner), name);
    bool taken = GetLastError() == ERROR_ALREADY_EXISTS;
    Owner *o = h ? MapViewOfFile(h, FILE_MAP_ALL_ACCESS, 0, 0, sizeof *o) : NULL;
    if (o && !taken) {
        o->program = GetCurrentProcessId();
        own[browser].name = h;
        own[browser].owner = o;
        return true;
    }
    if (o) { *was = *o; UnmapViewOfFile(o); }
    if (h) CloseHandle(h);
    return false;
}

bool wf_own_folder(int browser, const wchar_t *folder) {
    static bool at_end;
    wchar_t name[64];
    Owner was = { 0 };
    uint64_t h = 14695981039346656037u;
    if (!at_end) at_end = !atexit(end_all);
    for (const wchar_t *c = folder; *c; c++) h = (h ^ towlower(*c)) * 1099511628211u;
    swprintf(name, 64, L"Local\\webferatu-%016llx", (unsigned long long)h);
    return take(browser, name, &was) || (end_orphan(was) && take(browser, name, &was));
}

// WebView2 starts another process by itself when the one before has ended.
void wf_own_browser(Slot *s) {
    enum { VIEW_BROWSER = 37 };
    int b = wf_browser(s);
    CALL(s->view, VIEW_BROWSER, (void *, UINT32 *), &s->process);
    if (!s->process || wf_owns(b, s->process)) return;
    HANDLE p = OpenProcess(PROCESS_TERMINATE | PROCESS_DUP_HANDLE | SYNCHRONIZE, FALSE, s->process), its = NULL;
    if (!p) return;
    if (own[b].process) { if (own[b].name) leave(own[b].process); else CloseHandle(own[b].process); }
    own[b].id = s->process;
    own[b].process = p;
    if (!own[b].name) return;
    own[b].owner->browser = s->process;
    DuplicateHandle(GetCurrentProcess(), own[b].name, p, &its, 0, FALSE, DUPLICATE_SAME_ACCESS);
}

bool wf_owns(int b, uint32_t process) { return own[b].process && own[b].id == process; }

void wf_disown(int b, int how) {
    if (own[b].process && how == KILLED) TerminateProcess(own[b].process, 1);
    if (own[b].process) { if (own[b].name) leave(own[b].process); else CloseHandle(own[b].process); }
    if (own[b].owner) UnmapViewOfFile(own[b].owner);
    // The folder of one that does not answer stays taken.
    if (own[b].name && how != SILENT_ONE) CloseHandle(own[b].name);
    own[b].process = own[b].name = NULL;
    own[b].owner = NULL;
}
