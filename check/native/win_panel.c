// Windows: the page of a panel, its process, its keys, and windows that nobody asked for.
#include "../../webferatu/native/win/panel.h"
#include <stdio.h>
#include <winhttp.h>
#include <stdlib.h>
#include <string.h>

static const IID ENVIRONMENT_13 = { 0xaf641f58, 0x72b2, 0x11ee, { 0xb9, 0x62, 0x02, 0x42, 0xac, 0x12, 0x00, 0x02 } };
static const IID VIEW_2 = { 0x9e8f0cf8, 0xe670, 0x4b5e, { 0xb2, 0xbc, 0x73, 0xe0, 0x61, 0xe3, 0x18, 0x4c } };

uint32_t check_windows(void);
uint32_t check_focused(uint64_t h);

static Slot *panel(uint64_t h) { for (Slot *s = wf_slots(); s; s = s->next) if (s->window == h && s->panel) return s; return NULL; }

static void turns(DWORD most, bool (*done)(uint64_t), uint64_t what) {
    MSG m;
    for (ULONGLONG end = GetTickCount64() + most; GetTickCount64() < end && !done(what);) {
        while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); }
        Sleep(5);
    }
}

uint32_t check_hidden(uint64_t h) { Slot *s = panel(h); return !s || s->veiled; }

static bool has_keys(uint64_t h) { return check_focused(h); }
uint32_t check_focus(uint64_t h) {
    Slot *s = panel(h);
    if (!s || !s->controller) return 0;
    s->in->keys = s->life;
    CALL(s->controller, CONTROLLER_FOCUS, (void *, int), 0);
    turns(2000, has_keys, h);
    return s->in->keys == s->life;
}

static wchar_t *wanted;
static uint32_t found;
static bool looked_at;
static bool has_looked(uint64_t none) { (void)none; return looked_at; }

static bool shows(void *process) {
    void *frames = NULL, *each = NULL;
    BOOL more = FALSE;
    bool yes = false;
    CALL(process, 4, (void *, void **), &frames);
    if (frames) CALL(frames, 3, (void *, void **), &each);
    if (each) CALL(each, 3, (void *, BOOL *), &more);
    while (more && !yes) {
        void *frame = NULL;
        CALL(each, 4, (void *, void **), &frame);
        wchar_t *at = wf_take(frame, 4);
        yes = at && !wcscmp(at, wanted);
        free(at);
        RELEASE(frame);
        CALL(each, 5, (void *, BOOL *), &more);
    }
    RELEASE(each); RELEASE(frames);
    return yes;
}

static void looks(Slot *s, void *result, void *all, uint32_t data) {
    (void)s; (void)result; (void)data;
    UINT32 count = 0;
    if (all) CALL(all, 3, (void *, UINT32 *), &count);
    for (UINT32 i = 0; i < count && !found; i++) {
        void *process = NULL, *info = NULL;
        CALL(all, 4, (void *, UINT32, void **), i, &process);
        if (process && shows(process)) CALL(process, 3, (void *, void **), &info);
        if (info) CALL(info, 3, (void *, INT32 *), (INT32 *)&found);
        RELEASE(info); RELEASE(process);
    }
    looked_at = true;
}

// The process that shows the page. Without a window: the browser of the last one.
uint32_t check_process(uint64_t h) {
    enum { BROWSER = 37, ENVIRONMENT = 67, ALL_PROCESSES = 25 };
    static uint32_t browser;
    if (!h) return browser;
    Slot *s = panel(h);
    void *view = NULL, *environment = NULL, *wide = NULL;
    if (!s || !s->view) return 0;
    CALL(s->view, BROWSER, (void *, uint32_t *), &browser);
    found = 0; looked_at = false;
    wanted = wf_take(s->view, VIEW_SOURCE);
    QUERY(s->view, &VIEW_2, &view);
    if (view) CALL(view, ENVIRONMENT, (void *, void **), &environment);
    if (environment) QUERY(environment, &ENVIRONMENT_13, &wide);
    void *w = wf_when(s->life, looks, 0);
    if (wide && SUCCEEDED(CALL(wide, ALL_PROCESSES, (void *, void *), w))) turns(3000, has_looked, 0);
    RELEASE(w); RELEASE(wide); RELEASE(environment); RELEASE(view);
    free(wanted);
    return found;
}
uint32_t check_alive(uint32_t pid) {
    HANDLE p = pid ? OpenProcess(SYNCHRONIZE, FALSE, pid) : NULL;
    bool lives = p && WaitForSingleObject(p, 0) == WAIT_TIMEOUT;
    if (p) CloseHandle(p);
    return lives;
}

void check_own_clipboard(void) {}
uint32_t check_copied(uint8_t *out, size_t len) {
    char *t = NULL;
    if (!OpenClipboard(NULL)) return 0;
    HANDLE h = GetClipboardData(CF_UNICODETEXT);
    const wchar_t *all = h ? GlobalLock(h) : NULL;
    if (all) { t = wf_narrow(all); GlobalUnlock(h); }
    CloseClipboard();
    size_t n = t ? strlen(t) : 0;
    if (n > len) n = len;
    if (n) memcpy(out, t, n);
    free(t);
    return (uint32_t)n;
}

// One thread looks for windows of the system all the time: see `check_windows`.
uint32_t check_catch_questions(void) { check_windows(); return 1; }
uint32_t check_questions(void) { return check_windows(); }
uint32_t check_catch_file_windows(void) { check_windows(); return 1; }
uint32_t check_file_windows(void) { return 0; }

// The page asks for both. 0: it waits, 2: it has them, 3: no.
static uint32_t said;
static void hears(Slot *s, void *result, void *json, uint32_t data) { (void)s; (void)result; (void)data; const wchar_t *all = json; said = all && wcsstr(all, L"\"yes\"") ? 2 : 3; }
uint32_t check_camera_said(void) { return said; }
static bool has_said(uint64_t none) { (void)none; return said != 0; }
uint32_t check_camera(uint64_t h) {
    Slot *s = panel(h);
    if (!s || !s->view) return 9;
    said = 0;
    void *w = wf_when(s->life, hears, 0);
    wf_ask(s, L"navigator.mediaDevices.getUserMedia({audio:true,video:true}).then(()=>'yes',e=>{console.warn('camera',e.name);return 'no'})", true, w);
    RELEASE(w);
    turns(1000, has_said, 0);
    return said;
}

// Else the check itself would wait for good when the app hears nothing any more.
void blood_win_wake_ui(void);
static void CALLBACK wakes(HWND w, UINT m, UINT_PTR id, DWORD t) { (void)w; (void)m; (void)id; (void)t; blood_win_wake_ui(); }
uint32_t check_panel_browser(uint64_t h, uint32_t what) {
    enum { BROWSER = 37, ENDS = 0, OTHER = 2 };
    uint32_t id = 0;
    Slot *s = panel(h);
    if (!s || !s->view) return 0;
    CALL(s->view, BROWSER, (void *, uint32_t *), &id);
    if (what == OTHER) { wf_environment_other(s); return 1; }
    HANDLE p = OpenProcess(PROCESS_TERMINATE | PROCESS_SUSPEND_RESUME, FALSE, id);
    LONG (NTAPI *still)(HANDLE) = (void *)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtSuspendProcess");
    static UINT_PTR clock;
    if (!clock) clock = SetTimer(NULL, 0, 1000, wakes);
    bool good = p && (what == ENDS ? TerminateProcess(p, 1) : still && still(p) >= 0);
    if (p) CloseHandle(p);
    return good;
}

// As if a proxy were set in Windows. Only our own question hears it: nothing is written, and the browser asks for itself.
static BOOL WINAPI some_proxy(WINHTTP_CURRENT_USER_IE_PROXY_CONFIG *set) {
    static const wchar_t ALL[] = L"127.0.0.1:9";
    *set = (WINHTTP_CURRENT_USER_IE_PROXY_CONFIG){ .lpszProxy = GlobalAlloc(GPTR, sizeof ALL) };
    if (set->lpszProxy) memcpy(set->lpszProxy, ALL, sizeof ALL);
    return TRUE;
}
void check_proxy(uint32_t on) {
    BYTE *me = (BYTE *)GetModuleHandleW(NULL);
    IMAGE_NT_HEADERS *head = (void *)(me + ((IMAGE_DOS_HEADER *)me)->e_lfanew);
    DWORD at = head->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress;
    void *asks = (void *)GetProcAddress(GetModuleHandleW(L"winhttp.dll"), "WinHttpGetIEProxyConfigForCurrentUser"), *ours = (void *)some_proxy;
    for (IMAGE_IMPORT_DESCRIPTOR *d = (void *)(me + at); at && d->Name; d++)
        for (void **f = (void **)(me + d->FirstThunk); *f; f++) {
            DWORD was;
            if (*f != (on ? asks : ours) || !VirtualProtect(f, sizeof *f, PAGE_READWRITE, &was)) continue;
            *f = on ? ours : asks;
            VirtualProtect(f, sizeof *f, was, &was);
        }
}

uint32_t check_past_proxies(uint64_t h) {
    enum { BROWSER = 37, COMMAND_LINE = 60 };
    struct { USHORT size, most; wchar_t *text; wchar_t room[8000]; } line = { 0 };
    uint32_t id = 0;
    Slot *s = panel(h);
    if (!s || !s->view) return 0;
    CALL(s->view, BROWSER, (void *, uint32_t *), &id);
    HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, id);
    LONG (NTAPI *query)(HANDLE, int, void *, ULONG, ULONG *) = (void *)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtQueryInformationProcess");
    bool read = p && query && query(p, COMMAND_LINE, &line, sizeof line - sizeof *line.room, NULL) >= 0;
    if (p) CloseHandle(p);
    return read && line.text ? wcsstr(line.text, L"--no-proxy-server") ? 1 : 2 : 0;
}

// The person who points.
void check_mouse(uint64_t h, float x, float y, uint32_t kind);
void check_move(uint64_t h, float x, float y) { check_mouse(h, x, y, 1); }
void check_hand(uint64_t h, float x, float y) { check_mouse(h, x, y, 1); }
uint32_t check_pointers(uint64_t h) { Slot *s = panel(h); return s && s->panel->pointer; }
float check_outline(uint64_t h, uint32_t what) {
    Slot *s = panel(h);
    if (!s || !s->panel->mark.shown) return -1;
    const float all[] = { s->panel->mark.at.x, s->panel->mark.at.y, s->panel->mark.at.w, s->panel->mark.at.h };
    return all[what & 3] * s->zoom;
}
void check_magnify(uint64_t h, float by) {
    wchar_t with[80];
    Slot *s = panel(h);
    swprintf(with, 80, L"{\"pageScaleFactor\":%.1f}", by);
    if (s) wf_tool(s, L"", L"Emulation.setPageScaleFactor", with, NULL, 0);
}
