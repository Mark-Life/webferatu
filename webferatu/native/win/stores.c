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
    if (p->memory) { swprintf(p->profile, 72, L"m%u", ++privates); return; }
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
    wf_keep(&trusted, own);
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

bool wf_panel_options(Slot *s, wchar_t *profile, bool *memory) {
    if (wf_store_waits(s)) return false;
    wcscpy(profile, s->panel->profile);
    *memory = s->panel->memory;
    return true;
}

static void leaves(Slot *s) {
    wchar_t profile[72];
    wcscpy(profile, s->panel->profile);
    webferatu_close(s->window, s->n);
    for (Slot *o = wf_slots(); o; o = o->next) if (o->panel && !o->asked_for && !o->dead && o->panel->wanted && !wcscmp(o->panel->profile, profile)) wf_environment(o->kind, o->life);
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
    wf_environment(s->kind, s->life);
}
