// A browser is of one program only, and ends with it. So a page without end cannot keep another program waiting.
#include "win.h"
#include <stdio.h>
#include <wctype.h>

// `name`: a folder is taken while this exists. The browser holds it too, so nobody starts in one that is ending.
static struct { HANDLE name, process; UINT32 id; } own[BROWSERS];

bool wf_own_folder(int browser, const wchar_t *folder) {
    wchar_t name[64];
    uint64_t h = 14695981039346656037u;
    for (const wchar_t *c = folder; *c; c++) h = (h ^ towlower(*c)) * 1099511628211u;
    swprintf(name, 64, L"Local\\webferatu-%016llx", (unsigned long long)h);
    HANDLE mine = CreateMutexW(NULL, FALSE, name);
    bool taken = GetLastError() == ERROR_ALREADY_EXISTS;
    if (mine && !taken) { own[browser].name = mine; return true; }
    if (mine) CloseHandle(mine);
    return false;
}

static HANDLE job(void) {
    static HANDLE all;
    if (all) return all;
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limit = { .BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE };
    all = CreateJobObjectW(NULL, NULL);
    if (all) SetInformationJobObject(all, JobObjectExtendedLimitInformation, &limit, sizeof limit);
    return all;
}

void wf_own_browser(Slot *s) {
    enum { VIEW_BROWSER = 37 };
    int b = wf_browser(s);
    CALL(s->view, VIEW_BROWSER, (void *, UINT32 *), &s->process);
    if (!s->process || own[b].process) return;
    HANDLE p = OpenProcess(PROCESS_TERMINATE | PROCESS_SET_QUOTA | PROCESS_DUP_HANDLE, FALSE, s->process), its = NULL;
    if (!p) return;
    own[b].id = s->process;
    own[b].process = p;
    if (job()) AssignProcessToJobObject(job(), p);
    DuplicateHandle(GetCurrentProcess(), own[b].name, p, &its, 0, FALSE, DUPLICATE_SAME_ACCESS);
}

bool wf_owns(int b, uint32_t process) { return own[b].process && own[b].id == process; }

void wf_disown(int b, int how) {
    if (own[b].process && how == KILLED) TerminateProcess(own[b].process, 1);
    if (own[b].process) CloseHandle(own[b].process);
    // The folder of one that does not answer stays taken.
    if (own[b].name && how != SILENT_ONE) CloseHandle(own[b].name);
    own[b].process = own[b].name = NULL;
}
