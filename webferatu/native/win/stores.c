// The stores of panels: each is a profile of its own in the folder of the panels.
#include "panel.h"
#include <bcrypt.h>
#include <stdio.h>
#include <stdlib.h>

static const IID PROFILE_2 = { 0xfa740d4b, 0x5eae, 0x4344, { 0xa8, 0xad, 0x74, 0xbe, 0x31, 0x92, 0x53, 0x97 } };
// Certificates that got a yes, each after the store that it counts for. Until the program ends.
static Text *trusted;

// A profile takes few signs, and Windows does not tell `A` from `a`. So the name of a store is hashed.
void wf_name_profile(Panel *p, const char *store, size_t len) {
    static unsigned privates;
    BYTE hash[32];
    p->memory = !len;
    if (p->memory) { swprintf(p->profile, 72, L"m%lu-%u", GetCurrentProcessId(), ++privates); return; }
    BCRYPT_ALG_HANDLE sha = NULL;
    bool good = !BCryptOpenAlgorithmProvider(&sha, BCRYPT_SHA256_ALGORITHM, NULL, 0) && !BCryptHash(sha, NULL, 0, (PUCHAR)store, (ULONG)len, hash, sizeof hash);
    if (sha) BCryptCloseAlgorithmProvider(sha, 0);
    *p->profile = 0;
    for (int i = 0; good && i < 32; i++) swprintf(p->profile + 2 * i, 3, L"%02x", hash[i]);
}

static wchar_t *in_store(Slot *s, const wchar_t *what) { return wf_join(s->panel->profile, L" ", what, NULL); }

bool wf_trusts(Slot *s, const wchar_t *what) {
    wchar_t *own = in_store(s, what);
    bool yes = false;
    for (Text *t = trusted; own && t && !yes; t = t->next) yes = !wcscmp(t->text, own);
    free(own);
    return yes;
}

void wf_trust(Slot *s, const wchar_t *what) {
    wchar_t *own = in_store(s, what);
    wf_remember(&trusted, own);
    free(own);
}

static void trust_nothing(const wchar_t *profile) {
    size_t len = wcslen(profile);
    for (Text **at = &trusted; *at;) {
        Text *t = *at;
        if (wcsncmp(t->text, profile, len) || t->text[len] != ' ') { at = &t->next; continue; }
        *at = t->next;
        free(t);
    }
}

bool wf_store_waits(Slot *s) {
    if (s->panel->clears) return false;
    for (Slot *o = wf_slots(); o; o = o->next) if (o->panel && o->panel->clears && !wcscmp(o->panel->profile, s->panel->profile)) return true;
    return false;
}

// Chromium holds the cookies and the values of a store for some time after its last panel, mostly 30 ms. A panel that opens then may have
// none, and nothing says so. The files tell when it is over. A second program with the same store holds it for good, so there is an end to it.
enum { LOOKS_AGAIN = 15, LEFT_BY_THEN = 2000 };
static ULONGLONG free_by;
void wf_store_left(Slot *s) { if (!s->panel->memory) free_by = GetTickCount64() + LEFT_BY_THEN; }

// Chromium lets others read `LOCK`, but not remove it.
static bool locked(const wchar_t *store, const wchar_t *name) {
    wchar_t *at = wf_join(store, name, NULL);
    HANDLE file = at ? CreateFileW(at, DELETE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL) : NULL;
    bool yes = file == INVALID_HANDLE_VALUE && GetLastError() == ERROR_SHARING_VIOLATION;
    if (file && file != INVALID_HANDLE_VALUE) CloseHandle(file);
    free(at);
    return yes;
}

static bool held(Slot *s) {
    wchar_t folder[3 * MAX_PATH];
    if (!free_by) free_by = GetTickCount64() + LEFT_BY_THEN;
    if (s->panel->memory || GetTickCount64() > free_by || !wf_panels_folder(folder, 3 * MAX_PATH)) return false;
    for (Slot *o = wf_slots(); o; o = o->next) if (o != s && o->panel && o->asked_for && !o->dead && !wcscmp(o->panel->profile, s->panel->profile)) return false;
    wchar_t *store = wf_join(folder, L"\\EBWebView\\WV2Profile_", s->panel->profile, NULL);
    bool yes = store && (locked(store, L"\\Network\\Cookies") || locked(store, L"\\Local Storage\\leveldb\\LOCK"));
    free(store);
    return yes;
}

static void CALLBACK looks_again(HWND hwnd, UINT message, UINT_PTR timer, DWORD time) {
    (void)hwnd; (void)message; (void)time;
    KillTimer(NULL, timer);
    uint64_t lives[256];
    int count = 0;
    for (Slot *s = wf_slots(); s && count < 256; s = s->next) if (s->panel && s->panel->late) { s->panel->late = false; lives[count++] = s->life; }
    for (int i = 0; i < count; i++) { Slot *s = wf_living(lives[i]); if (s && !s->asked_for && !s->dead) wf_environment(s); }
}

void wf_panel_later(Slot *s) {
    // 30, 120, 480 ms, and with the other arguments 15, 60, 240, 960, 3840.
    int n = s->panel->sent_back, twice = !n ? 0 : n < 4 ? 2 * n - 1 : 2 * (n - 4);
    if (!s->panel->late) SetTimer(NULL, 0, LOOKS_AGAIN << twice, looks_again);
    s->panel->late = true;
}

bool wf_panel_options(Slot *s, wchar_t *profile, bool *memory) {
    if (wf_store_waits(s)) return false;
    if (held(s)) {
        wf_panel_later(s);
        return false;
    }
    wcscpy(profile, s->panel->profile);
    *memory = s->panel->memory;
    return true;
}

static void leaves(Slot *s) {
    wchar_t profile[72];
    wcscpy(profile, s->panel->profile);
    webferatu_close(s->window, s->n);
    for (Slot *o = wf_slots(); o; o = o->next) if (o->panel && !o->asked_for && !o->dead && o->panel->wanted && !wcscmp(o->panel->profile, profile)) wf_environment(o);
}

static void emptied(Slot *s, void *result, void *nothing, uint32_t data) { (void)result; (void)nothing; (void)data; if (s->panel->clears) leaves(s); }

void wf_empty_store(Slot *s) {
    void *p = s->view ? wf_profile(s) : NULL, *wide = NULL, *w = wf_when(s->life, emptied, 0);
    if (s->view) CALL(s->view, VIEW_FORGET_CERTIFICATES, (void *, void *), NULL);
    if (p) QUERY(p, &PROFILE_2, &wide);
    bool begun = wide && w && SUCCEEDED(CALL(wide, PROFILE_CLEAR, (void *, void *), w));
    RELEASE(wide); RELEASE(p); RELEASE(w);
    if (!begun && s->panel->clears) leaves(s);
}

// A store is emptied through a page of it. If no panel is open, one that nobody sees comes and goes.
void webferatu_forget(const uint8_t *store, size_t len) {
    static uint32_t emptiers = 0x80000000;
    if (!len || !wf_runtime()) return;
    Panel named = { 0 };
    wf_name_profile(&named, (const char *)store, len);
    trust_nothing(named.profile);
    for (Slot *s = wf_slots(); s; s = s->next) {
        if (!s->panel || wcscmp(s->panel->profile, named.profile)) continue;
        if (s->panel->clears) return;
        if (s->panel->open) { wf_empty_store(s); return; }
    }
    Window *w = wf_room_of(~0ULL);
    Slot *s = w ? wf_new_slot(w, emptiers++, PANELS) : NULL;
    if (!s) return;
    wcscpy(s->panel->profile, named.profile);
    s->panel->clears = true;
    wf_waits(s);
    wf_environment(s);
}
