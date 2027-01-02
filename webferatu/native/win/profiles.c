// The folders that WebView2 makes for private pages, and never removes: about 1 MB each. Nothing of a page is in them.
#include "win.h"
#include <stdio.h>
#include <stdlib.h>

// What may not go: the pages of this program that are open, and what comes after `newest` while this runs.
// `panels`: a private one can go on in a window that its page has opened, so none of them goes.
typedef struct { bool panels; wchar_t folder[3 * MAX_PATH]; size_t count; uint64_t newest, lives[]; } Sweep;
static volatile LONG sweeping;

static void remove_tree(const wchar_t *path) {
    wchar_t all[4 * MAX_PATH];
    WIN32_FIND_DATAW f;
    if (swprintf(all, 4 * MAX_PATH, L"%ls\\*", path) < 0) return;
    HANDLE h = FindFirstFileW(all, &f);
    for (BOOL more = h != INVALID_HANDLE_VALUE; more; more = FindNextFileW(h, &f)) {
        if (!wcscmp(f.cFileName, L".") || !wcscmp(f.cFileName, L"..")) continue;
        if (swprintf(all, 4 * MAX_PATH, L"%ls\\%ls", path, f.cFileName) < 0) continue;
        bool inside = f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY, link = f.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT;
        if (inside && !link) remove_tree(all); else if (inside) RemoveDirectoryW(all); else DeleteFileW(all);
    }
    if (h != INVALID_HANDLE_VALUE) FindClose(h);
    RemoveDirectoryW(path);
}

static bool runs(DWORD program) {
    HANDLE h = OpenProcess(SYNCHRONIZE, FALSE, program);
    if (!h) return GetLastError() != ERROR_INVALID_PARAMETER;
    bool yes = WaitForSingleObject(h, 0) == WAIT_TIMEOUT;
    CloseHandle(h);
    return yes;
}

static bool needed(const Sweep *s, DWORD program, uint64_t life) {
    if (program != GetCurrentProcessId()) return runs(program);
    // 0: the page that holds a browser.
    if (s->panels || !life || life > s->newest) return true;
    for (size_t i = 0; i < s->count; i++) if (s->lives[i] == life) return true;
    return false;
}

static DWORD WINAPI sweep(void *arg) {
    Sweep *s = arg;
    wchar_t path[4 * MAX_PATH];
    WIN32_FIND_DATAW f;
    swprintf(path, 4 * MAX_PATH, L"%ls\\EBWebView\\WV2Profile_*", s->folder);
    HANDLE h = FindFirstFileW(path, &f);
    for (BOOL more = h != INVALID_HANDLE_VALUE; more; more = FindNextFileW(h, &f)) {
        unsigned long program = 0; unsigned long long life = 0;
        // The name of a store has no `m` and no `w`.
        if (swscanf(f.cFileName, s->panels ? L"WV2Profile_m%lu-%llu" : L"WV2Profile_w%lu-%llu", &program, &life) != 2 || needed(s, program, life)) continue;
        if (swprintf(path, 4 * MAX_PATH, L"%ls\\EBWebView\\%ls", s->folder, f.cFileName) > 0) remove_tree(path);
    }
    if (h != INVALID_HANDLE_VALUE) FindClose(h);
    free(s);
    InterlockedExchange(&sweeping, 0);
    return 0;
}

void wf_sweep_profiles(const wchar_t *folder, bool panels) {
    size_t n = 1;
    if (InterlockedCompareExchange(&sweeping, 1, 0)) return;
    for (Slot *x = wf_slots(); x; x = x->next) n++;
    Sweep *s = calloc(1, sizeof *s + n * sizeof *s->lives);
    if (s) {
        s->panels = panels;
        wcsncpy(s->folder, folder, 3 * MAX_PATH - 1);
        for (Slot *x = wf_slots(); x; x = x->next) { s->lives[s->count++] = x->life; if (x->life > s->newest) s->newest = x->life; }
        HANDLE t = CreateThread(NULL, 0, sweep, s, 0, NULL);
        if (t) { CloseHandle(t); return; }
        free(s);
    }
    InterlockedExchange(&sweeping, 0);
}
