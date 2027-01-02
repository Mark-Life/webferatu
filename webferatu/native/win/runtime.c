// WebView2 itself: where it is, its processes, and the objects that it calls.
#include "win.h"
#include <objbase.h>
#include <stdio.h>
#include <stdlib.h>
#include <tlhelp32.h>

static const IID UNKNOWN = { 0, 0, 0, { 0xc0, 0, 0, 0, 0, 0, 0, 0x46 } };
static const IID OPTIONS = { 0x2fde08a8, 0x1e9a, 0x4766, { 0x8c, 0x05, 0x95, 0xa9, 0xce, 0xb9, 0xd1, 0xc5 } };
static const IID CAME = { 0x4e8a3389, 0xc9d8, 0x4bd2, { 0xb6, 0xb5, 0x12, 0x4f, 0xee, 0x6c, 0xc1, 0x4d } };
const IID WF_ENVIRONMENT_10 = { 0xee0eb9df, 0x6f12, 0x46ce, { 0xb5, 0x3f, 0x3f, 0x47, 0xb9, 0xc9, 0x28, 0xe0 } };

typedef struct { void **table; LONG held; uint64_t life; WhenCalled f; uint32_t data; } When;

static HRESULT STDMETHODCALLTYPE when_query(When *w, const IID *iid, void **out) {
    if (!IsEqualGUID(iid, &UNKNOWN)) { *out = NULL; return E_NOINTERFACE; }
    InterlockedIncrement(&w->held);
    *out = w;
    return S_OK;
}
static ULONG STDMETHODCALLTYPE when_hold(When *w) { return (ULONG)InterlockedIncrement(&w->held); }
static ULONG STDMETHODCALLTYPE when_release(When *w) {
    LONG left = InterlockedDecrement(&w->held);
    if (!left) free(w);
    return (ULONG)left;
}
static HRESULT STDMETHODCALLTYPE when_called(When *w, void *a, void *b) {
    Slot *s = wf_living(w->life);
    if (w->f == wf_kept) wf_kept(NULL, a, b, w->data);
    else if (s && w->f != wf_made && !wf_heard(s)) return S_OK;
    else if (s) w->f(s, a, b, w->data);
    else if (w->f == wf_made && b) wf_close_controller(b);
    return S_OK;
}
static void *when_table[] = { when_query, when_hold, when_release, when_called };

// WebView2 holds it from here on: the caller releases its own hold.
void *wf_when(uint64_t life, WhenCalled f, uint32_t data) {
    When *w = calloc(1, sizeof *w);
    if (w) *w = (When){ when_table, 1, life, f, data };
    return w;
}

// The options of an environment: an object that only answers.
typedef struct { void **table; const wchar_t *arguments; } Options;

static HRESULT give(wchar_t **out, const wchar_t *s) {
    size_t size = (wcslen(s) + 1) * sizeof *s;
    *out = CoTaskMemAlloc(size);
    if (!*out) return E_OUTOFMEMORY;
    memcpy(*out, s, size);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE options_query(Options *o, const IID *iid, void **out) {
    bool known = IsEqualGUID(iid, &UNKNOWN) || IsEqualGUID(iid, &OPTIONS);
    *out = known ? o : NULL;
    return known ? S_OK : E_NOINTERFACE;
}
static ULONG STDMETHODCALLTYPE options_hold(Options *o) { (void)o; return 1; }
static HRESULT STDMETHODCALLTYPE options_arguments(Options *o, wchar_t **out) { return give(out, o->arguments); }
static HRESULT STDMETHODCALLTYPE options_none(Options *o, wchar_t **out) { (void)o; *out = NULL; return S_OK; }
// The oldest runtime that has all that we call.
static HRESULT STDMETHODCALLTYPE options_version(Options *o, wchar_t **out) { (void)o; return give(out, L"120.0.2210.55"); }
static HRESULT STDMETHODCALLTYPE options_no(Options *o, BOOL *out) { (void)o; *out = FALSE; return S_OK; }
static HRESULT STDMETHODCALLTYPE options_put(Options *o, void *v) { (void)o; (void)v; return E_NOTIMPL; }
static void *options_table[] = { options_query, options_hold, options_hold, options_arguments, options_put, options_none, options_put, options_version, options_put, options_no, options_put };

// Not there in any frame: showOpenFilePicker, showSaveFilePicker and showDirectoryPicker. Their windows would be of the system.
#define NO_PICKERS L" --disable-blink-features=FileSystemAccessLocal"
// The browser itself asks the web for nothing. With that on, the first page of a new browser came 5 seconds late in 7 of 30 starts, and without it in 0 of 30.
#define QUIET L" --disable-background-networking --disable-component-update"
// Port 9 of this computer: nothing listens there. `<-loopback>`: also what is on this computer goes through it.
#define DEAD L" --proxy-server=127.0.0.1:9 --proxy-bypass-list=<-loopback> --force-webrtc-ip-handling-policy=disable_non_proxied_udp --disable-quic"
static const wchar_t *const ARGUMENTS[KINDS] = {
    (L"--host-resolver-rules=\"MAP webferatu.localhost ~NOTFOUND\"" NO_PICKERS QUIET),
    (L"--host-resolver-rules=\"MAP localhost ~NOTFOUND,MAP *.localhost ~NOTFOUND,MAP localhost. ~NOTFOUND,MAP *.localhost. ~NOTFOUND,MAP 127.* ~NOTFOUND,MAP 0.0.0.0 ~NOTFOUND,MAP ::1 ~NOTFOUND,MAP :: ~NOTFOUND,MAP ::ffff:* ~NOTFOUND\" --force-webrtc-ip-handling-policy=disable_non_proxied_udp" NO_PICKERS QUIET),
    (L"--host-resolver-rules=\"MAP * ~NOTFOUND\"" DEAD NO_PICKERS QUIET),
};
static const wchar_t *const FOLDERS[KINDS] = { L"web", L"not-local", L"nothing" };
static Options options[KINDS];

typedef HRESULT (STDAPICALLTYPE *Create)(const wchar_t *browser, const wchar_t *folder, void *options, void *when);
typedef HRESULT (STDAPICALLTYPE *CreateInside)(bool check_running, int kind, const wchar_t *folder, void *options, void *when);
static Create create;
static CreateInside create_inside;

static bool load(const wchar_t *folder, const wchar_t *version) {
#if defined(_M_ARM64)
    const wchar_t *cpu = L"arm64";
#else
    const wchar_t *cpu = L"x64";
#endif
    wchar_t path[2 * MAX_PATH];
    if (swprintf(path, 2 * MAX_PATH, L"%ls%ls%ls\\EBWebView\\%ls\\EmbeddedBrowserWebView.dll", folder, version ? L"\\" : L"", version ? version : L"", cpu) < 0) return false;
    HMODULE m = LoadLibraryExW(path, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
    create_inside = m ? (CreateInside)(void *)GetProcAddress(m, "CreateWebViewEnvironmentWithOptionsInternal") : NULL;
    return create_inside != NULL;
}

static bool read(HKEY root, const wchar_t *group, const wchar_t *name, wchar_t *out) {
    wchar_t key[200];
    swprintf(key, 200, L"SOFTWARE\\Microsoft\\EdgeUpdate\\%ls\\{F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}", group);
    DWORD size = MAX_PATH * sizeof *out;
    return RegGetValueW(root, key, name, RRF_RT_REG_SZ | RRF_SUBKEY_WOW6432KEY, NULL, out, &size) == ERROR_SUCCESS;
}

// The loader of Microsoft when the app has it beside itself. Else the runtime is asked directly, as the loader does: then no app needs that file.
bool wf_runtime(void) {
    static bool looked;
    if (looked) return create || create_inside;
    looked = true;
    wchar_t path[MAX_PATH + 32];
    DWORD len = GetModuleFileNameW(NULL, path, MAX_PATH);
    wchar_t *name = len && len < MAX_PATH ? wcsrchr(path, '\\') : NULL;
    if (name) {
        wcscpy(name + 1, L"WebView2Loader.dll");
        HMODULE m = LoadLibraryExW(path, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
        create = m ? (Create)(void *)GetProcAddress(m, "CreateCoreWebView2EnvironmentWithOptions") : NULL;
        if (create) return true;
    }
    const HKEY roots[] = { HKEY_LOCAL_MACHINE, HKEY_CURRENT_USER };
    for (int i = 0; i < 2; i++) {
        wchar_t folder[MAX_PATH], version[MAX_PATH];
        if (read(roots[i], L"ClientState", L"EBWebView", folder) && load(folder, NULL)) return true;
        if (read(roots[i], L"Clients", L"location", folder) && read(roots[i], L"Clients", L"pv", version) && load(folder, version)) return true;
    }
    return false;
}

// Pages write nothing there, as they are private. But WebView2 wants a folder, one for each command line.
static bool folder_of(int kind, wchar_t *out, size_t size) {
    wchar_t home[MAX_PATH], program[MAX_PATH];
    DWORD len = GetEnvironmentVariableW(L"LOCALAPPDATA", home, MAX_PATH);
    if (!len || len >= MAX_PATH || !GetModuleFileNameW(NULL, program, MAX_PATH)) return false;
    wchar_t *name = wcsrchr(program, '\\');
    return swprintf(out, size, L"%ls\\webferatu\\%ls\\%ls", home, name ? name + 1 : program, FOLDERS[kind]) > 0;
}

static void *environments[KINDS];
static bool asked[KINDS];

// How many folders have been tried: one whose browser does not answer stays as it is.
enum { TRIES = 8 };
static uint32_t tried[KINDS];

static void come(int kind, void *environment, bool newest) {
    if (!newest && (environments[kind] || !environment)) return;
    asked[kind] = false;
    if (environment) { RELEASE(environments[kind]); QUERY(environment, &WF_ENVIRONMENT_10, &environments[kind]); }
    uint64_t lives[256];
    int count = 0;
    for (Slot *s = wf_slots(); s && count < 256; s = s->next) if (s->kind == kind && (!s->asked_for || (s->again && !s->composition)) && !s->dead) lives[count++] = s->life;
    for (int i = 0; i < count; i++) {
        Slot *s = wf_living(lives[i]);
        if (!s) continue;
        s->again = false;
        if (environments[kind]) wf_begin(s, environments[kind]); else { s->dead = true; wf_line(s, "error", "webferatu: WebView2 did not start"); wf_note(s, STOPPED, CRASHED, 0, 0, 0, NULL); }
    }
}

typedef struct { void **table; int kind; uint32_t n; } Come;
static HRESULT STDMETHODCALLTYPE come_query(Come *c, const IID *iid, void **out) { bool known = IsEqualGUID(iid, &UNKNOWN) || IsEqualGUID(iid, &CAME); *out = known ? c : NULL; return known ? S_OK : E_NOINTERFACE; }
static ULONG STDMETHODCALLTYPE come_hold(Come *c) { (void)c; return 1; }
static HRESULT STDMETHODCALLTYPE come_called(Come *c, HRESULT r, void *environment) { come(c->kind, SUCCEEDED(r) ? environment : NULL, c->n == tried[c->kind]); return S_OK; }
static void *come_table[] = { come_query, come_hold, come_hold, come_called };
static Come comes[KINDS][TRIES];

static wchar_t folders[KINDS][3 * MAX_PATH];
static void ask(int kind) {
    wchar_t *folder = folders[kind];
    uint32_t n = tried[kind];
    asked[kind] = true;
    options[kind] = (Options){ options_table, ARGUMENTS[kind] };
    comes[kind][n] = (Come){ come_table, kind, n };
    HRESULT r = E_FAIL;
    if (folder_of(kind, folder, 3 * MAX_PATH)) {
        size_t len = wcslen(folder);
        if (n) swprintf(folder + len, 3 * MAX_PATH - len, L"-%u", n + 1);
        wf_sweep_profiles(folder);
        r = create ? create(NULL, folder, &options[kind], &comes[kind][n]) : create_inside(true, 0, folder, &options[kind], &comes[kind][n]);
    }
    if (FAILED(r)) come(kind, NULL, true);
}

void wf_environment(int kind, uint64_t life) {
    Slot *s = wf_living(life);
    if (s) s->tries_at = tried[kind];
    if (asked[kind]) return;
    if (!environments[kind]) { ask(kind); return; }
    enum { NOW_AND_THEN = 16 };
    if (life % NOW_AND_THEN == 0) wf_sweep_profiles(folders[kind]);
    if (s) wf_begin(s, environments[kind]);
}

void wf_environment_again(int kind, uint64_t life) {
    Slot *s = wf_living(life);
    if (!s || s->composition) return;
    bool first = s->tries_at == tried[kind];
    if (first && tried[kind] + 1 == TRIES) return;
    s->again = true;
    s->tries_at = first ? ++tried[kind] : tried[kind];
    if (first) ask(kind);
    else if (!asked[kind] && environments[kind]) { s->again = false; wf_begin(s, environments[kind]); }
}

// Programs with the name of this one share its browser.
static bool alone(Slot *s) {
    wchar_t path[MAX_PATH] = L"";
    PROCESSENTRY32W e = { .dwSize = sizeof e };
    int n = 0;
    for (Slot *x = wf_slots(); x; x = x->next) if (x != s && x->kind == s->kind && !x->shut) return false;
    GetModuleFileNameW(NULL, path, MAX_PATH);
    const wchar_t *name = wcsrchr(path, '\\');
    HANDLE all = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    for (BOOL more = name && Process32FirstW(all, &e); more; more = Process32NextW(all, &e)) n += !_wcsicmp(e.szExeFile, name + 1);
    CloseHandle(all);
    return n == 1;
}

void wf_environment_leave(Slot *s) {
    enum { VIEW_BROWSER = 37 };
    int kind = s->kind;
    UINT32 id = 0;
    if (s->view) CALL(s->view, VIEW_BROWSER, (void *, UINT32 *), &id);
    HANDLE browser = id && alone(s) ? OpenProcess(PROCESS_TERMINATE, FALSE, id) : NULL;
    if (browser) { TerminateProcess(browser, 1); CloseHandle(browser); }
    if (asked[kind]) return;
    if (browser) wf_environment_gone(kind);
    else if (tried[kind] + 1 < TRIES) { tried[kind]++; wf_environment_gone(kind); }
}

void *wf_environment_now(int kind) { return environments[kind]; }

void wf_environment_gone(int kind) { RELEASE(environments[kind]); }
