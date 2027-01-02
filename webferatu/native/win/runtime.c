// WebView2 itself: where it is, its processes, and the objects that it calls.
#include "win.h"
#include <objbase.h>
#include <stdio.h>
#include <stdlib.h>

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
// For the check: a camera that is made up.
const wchar_t *wf_more_arguments = L"";
static HRESULT STDMETHODCALLTYPE options_arguments(Options *o, wchar_t **out) {
    wchar_t all[2000];
    return swprintf(all, 2000, L"%ls%ls", o->arguments, wf_more_arguments) < 0 ? E_FAIL : give(out, all);
}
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
    // Panels: no rule for addresses. Left out is what would open a window of the system or of Edge, which the app could not answer.
    (L"--disable-blink-features=FileSystemAccessLocal,WebUSB,WebHID,Serial,WebBluetooth,PaymentRequest,WebShare,EyeDropperAPI,FedCm,WebIdentityDigitalCredentials,WebOTP,DocumentPictureInPictureAPI,ScriptedSpeechRecognition,OnDeviceWebSpeechAvailable"),
};
static const wchar_t *const FOLDERS[KINDS] = { L"web", L"not-local", L"nothing", L"panels" };
static Options options[BROWSERS];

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

// Widgets write nothing there, as they are private. But WebView2 wants a folder, one for each command line. That of the panels has their stores.
static bool folder_of(int browser, uint32_t n, wchar_t *out, size_t size) {
    wchar_t home[MAX_PATH], program[MAX_PATH], number[16] = L"";
    DWORD len = GetEnvironmentVariableW(L"LOCALAPPDATA", home, MAX_PATH);
    if (!len || len >= MAX_PATH || !GetModuleFileNameW(NULL, program, MAX_PATH)) return false;
    wchar_t *name = wcsrchr(program, '\\');
    if (n) swprintf(number, 16, L"-%u", n + 1);
    return swprintf(out, size, L"%ls\\webferatu\\%ls\\%ls%ls%ls", home, name ? name + 1 : program, browser < KINDS ? L"" : L"pictures-", FOLDERS[browser % KINDS], number) > 0;
}

bool wf_panels_folder(wchar_t *out, size_t size) { return folder_of(PANELS, 0, out, size); }

static void *environments[BROWSERS];
static bool asked[BROWSERS];

// Folders of one kind. `asks`: how often a browser was asked for.
enum { TRIES = 64 };
static uint32_t asks[BROWSERS];

static void come(int kind, void *environment, bool newest) {
    if (!newest && (environments[kind] || !environment)) return;
    asked[kind] = false;
    if (environment) { RELEASE(environments[kind]); QUERY(environment, &WF_ENVIRONMENT_10, &environments[kind]); }
    uint64_t lives[256];
    int count = 0;
    for (Slot *s = wf_slots(); s && count < 256; s = s->next) if (wf_browser(s) == kind && (!s->asked_for || (s->again && !s->composition)) && !s->dead) lives[count++] = s->life;
    for (int i = 0; i < count; i++) {
        Slot *s = wf_living(lives[i]);
        if (!s) continue;
        s->again = false;
        if (environments[kind]) wf_begin(s, environments[kind]); else if (s->panel) wf_panel_stopped(s, CRASHED); else { s->dead = true; wf_line(s, "error", "webferatu: WebView2 did not start"); wf_note(s, STOPPED, CRASHED, 0, 0, 0, NULL); }
    }
}

typedef struct { void **table; int kind; uint32_t n; } Come;
static HRESULT STDMETHODCALLTYPE come_query(Come *c, const IID *iid, void **out) { bool known = IsEqualGUID(iid, &UNKNOWN) || IsEqualGUID(iid, &CAME); *out = known ? c : NULL; return known ? S_OK : E_NOINTERFACE; }
static ULONG STDMETHODCALLTYPE come_hold(Come *c) { (void)c; return 1; }
static HRESULT STDMETHODCALLTYPE come_called(Come *c, HRESULT r, void *environment) { come(c->kind, SUCCEEDED(r) ? environment : NULL, c->n == asks[c->kind]); return S_OK; }
static void *come_table[] = { come_query, come_hold, come_hold, come_called };
static Come comes[BROWSERS][TRIES];

static wchar_t folders[BROWSERS][3 * MAX_PATH];
// Copies of the app that run at the same time share the browser of the panels, as they have the same stores.
static Come *own(int browser) {
    if (browser == PANELS) return wf_panels_folder(folders[PANELS], 3 * MAX_PATH) ? &comes[PANELS][0] : NULL;
    for (uint32_t n = 0; n < TRIES; n++) {
        if (!folder_of(browser, n, folders[browser], 3 * MAX_PATH)) return NULL;
        if (wf_own_folder(browser, folders[browser])) return &comes[browser][n];
    }
    return NULL;
}

// Without the web the guard is a proxy of its own.
static bool has_proxy(int browser) { return browser % KINDS != NOTHING; }

static bool waits[BROWSERS];
// The browser of the panels can still run with what it was started with, also by another copy of the app, and takes no page with other arguments.
static bool turned;
static uint32_t turns[BROWSERS];
static void start(int browser) {
    static wchar_t arguments[BROWSERS][2000];
    waits[browser] = false;
    swprintf(arguments[browser], 2000, L"%ls%ls", ARGUMENTS[browser % KINDS], has_proxy(browser) && wf_no_proxy() != (browser == PANELS && turned) ? L" --no-proxy-server" : L"");
    options[browser] = (Options){ options_table, arguments[browser] };
    Come *c = own(browser);
    HRESULT r = E_FAIL;
    if (c) {
        *c = (Come){ come_table, browser, asks[browser] };
        wf_sweep_profiles(folders[browser], browser == PANELS);
        r = create ? create(NULL, folders[browser], &options[browser], c) : create_inside(true, 0, folders[browser], &options[browser], c);
    }
    if (FAILED(r)) come(browser, NULL, true);
}

static void start_all(void) { for (int b = 0; b < BROWSERS; b++) if (waits[b]) start(b); }

static void ask(int browser) {
    asked[browser] = waits[browser] = true;
    asks[browser]++;
    if (!has_proxy(browser) || wf_proxy_known(start_all)) start(browser);
}

static bool panels_open(void) { for (Slot *s = wf_slots(); s; s = s->next) if (s->panel && s->composition) return true; return false; }

void wf_environment(Slot *s) {
    int b = wf_browser(s);
    uint32_t turn = wf_proxy_turn();
    // What is open stays in its browser. The next page gets a new one, and the next panel when no other is open, as all share one folder.
    if (has_proxy(b) && turns[b] != turn && (b != PANELS || !panels_open())) wf_environment_gone(b);
    if (!asked[b] && !environments[b]) turns[b] = turn;
    if (!asked[b] && !environments[b]) ask(b);
    else if (!asked[b]) {
        enum { NOW_AND_THEN = 16 };
        if (!s->panel && s->life % NOW_AND_THEN == 0) wf_sweep_profiles(folders[b], false);
        wf_begin(s, environments[b]);
    }
    s->tries_at = asks[b];
}

void wf_environment_again(Slot *s) {
    int b = wf_browser(s);
    if (s->composition) return;
    s->again = true;
    if (s->tries_at == asks[b]) { wf_disown(b, SILENT_ONE); RELEASE(environments[b]); ask(b); }
    else if (!asked[b] && environments[b]) { s->again = false; wf_begin(s, environments[b]); }
    s->tries_at = asks[b];
}

void wf_environment_leave(Slot *loud) {
    int browser = wf_browser(loud);
    bool some = false;
    if (!wf_owns(browser, loud->process)) return;
    wf_disown(browser, KILLED);
    wf_environment_gone(browser);
    for (Slot *s = wf_slots(); s; s = s->next) {
        if (wf_browser(s) != browser || s->composition || s->shut || s->dead) continue;
        // What the ended one still answers is not for it.
        s->tries++;
        some = s->again = true;
    }
    if (some && !asked[browser]) ask(browser);
}

void wf_environment_silent(Slot *s) {
    int b = wf_browser(s);
    s->tries++;
    asked[b] = waits[b] = false;
    wf_environment_gone(b);
}

void wf_environment_other(Slot *s) {
    s->asked_for = false;
    if (s->tries_at == asks[PANELS]) { turned = !turned; wf_environment_gone(PANELS); }
    wf_panel_later(s);
}

void wf_environment_opened(void) {
    enum { OF_NO_TURN = UINT32_MAX };
    if (turned) turns[PANELS] = OF_NO_TURN;
    turned = false;
}

void *wf_environment_now(int browser) { return environments[browser]; }

void wf_environment_gone(int browser) {
    if (asked[browser]) return;
    wf_disown(browser, ENDED);
    RELEASE(environments[browser]);
}

void wf_environment_rest(int browser) {
    for (Slot *s = wf_slots(); s; s = s->next) if (wf_browser(s) == browser && !s->shut) return;
    wf_environment_gone(browser);
}
