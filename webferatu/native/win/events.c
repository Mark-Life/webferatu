// The questions that WebView2 tells as events: dialogs, sign-ins, certificates, camera, microphone and place.
#include "panel.h"
#include <bcrypt.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const IID PERMISSION_3 = { 0xe61670bc, 0x3dce, 0x4177, { 0x86, 0xd2, 0xc6, 0x29, 0xae, 0x3c, 0xb6, 0xac } };

static wchar_t *site_at(void *args, int place) {
    wchar_t *at = wf_take(args, place), *site = at ? wf_site(at) : NULL;
    free(at);
    return site;
}

static wchar_t *who_asks(Slot *s, void *args, int place) {
    wchar_t *at = wf_take(args, place), *page = wf_copy(s->panel->here), *site = at ? wf_site(at) : NULL;
    wchar_t *who = site && page ? wf_who(s, site, wcscmp(at, page)) : NULL;
    free(at); free(page); free(site);
    return who;
}

// Dialogs.
enum { DIALOG_ADDRESS = 3, DIALOG_KIND, DIALOG_TEXT, DIALOG_ACCEPT, DIALOG_GIVEN, DIALOG_RESULT = 9, DIALOG_WAIT };

static void dialog_then(Slot *s, Question *q, int how, wchar_t *const *with, int count) {
    (void)s;
    void *args = q->held->args;
    if (how != SAY_YES && how != SAY_TEXT) return;
    wchar_t *given = q->kind == PROMPT && how == SAY_YES ? wf_take(args, DIALOG_GIVEN) : NULL;
    const wchar_t *text = given ? given : how == SAY_TEXT && count ? with[0] : NULL;
    if (q->kind == PROMPT && text) CALL(args, DIALOG_RESULT, (void *, const wchar_t *), text);
    CALL(args, DIALOG_ACCEPT, (void *));
    free(given);
}

static void dialog(Slot *s, void *sender, void *args, uint32_t data) {
    (void)sender; (void)data;
    int kind = ALERT;
    CALL(args, DIALOG_KIND, (void *, int *), &kind);
    Question *q = wf_new_question(kind, 0, args, DIALOG_WAIT);
    if (!q) return;
    q->then = dialog_then;
    wchar_t *who = who_asks(s, args, DIALOG_ADDRESS), *text = wf_take(args, DIALOG_TEXT), *given = wf_take(args, DIALOG_GIVEN);
    const wchar_t *words[] = { who ? who : L"", text ? text : L"", given ? given : L"" };
    wf_question(s, q, 0, words, kind == PROMPT ? 3 : kind == LEAVE ? 1 : 2);
    free(who); free(text); free(given);
}

// Sign-ins that the server asks for, not the page.
enum { LOGIN_ADDRESS = 3, LOGIN_CHALLENGE, LOGIN_RESPONSE, LOGIN_CANCEL = 7, LOGIN_WAIT, NAME = 4, PASSWORD = 6 };

static void login_then(Slot *s, Question *q, int how, wchar_t *const *with, int count) {
    bool yes = how == SAY_LOGIN && count == 2;
    for (Held *h = q->held; h; h = h->next) {
        void *response = NULL;
        if (yes) CALL(h->args, LOGIN_RESPONSE, (void *, void **), &response);
        if (!response) { CALL(h->args, LOGIN_CANCEL, (void *, BOOL), TRUE); continue; }
        CALL(response, NAME, (void *, const wchar_t *), with[0]);
        CALL(response, PASSWORD, (void *, const wchar_t *), with[1]);
        RELEASE(response);
    }
    if (!yes) return;
    // The browser loads the page again by itself.
    s->panel->led = true;
    free(s->panel->login);
    s->panel->login = wf_copy(q->key);
}

// `Basic realm="a b"`
static wchar_t *realm_of(const wchar_t *challenge) {
    const wchar_t *at = challenge;
    while (*at && _wcsnicmp(at, L"realm=", 6)) at++;
    wchar_t *out = wf_copy(*at ? at + 6 : L""), *to = out;
    if (!out) return NULL;
    if (*out != '"') { out[wcscspn(out, L", ")] = 0; return out; }
    for (const wchar_t *c = out + 1; *c && *c != '"'; c++) { if (*c == '\\' && c[1]) c++; *to++ = *c; }
    *to = 0;
    return out;
}

static void login(Slot *s, void *sender, void *args, uint32_t data) {
    enum { AGAIN_ASKED = 1, GUARDED = 2 };
    (void)sender; (void)data;
    wchar_t *at = wf_take(args, LOGIN_ADDRESS), *challenge = wf_take(args, LOGIN_CHALLENGE), *host = at ? wf_host(at) : NULL, *realm = challenge ? realm_of(challenge) : NULL;
    // A password for `https` is none for `http`.
    wchar_t *key = host && realm ? wf_join(_wcsnicmp(at, L"https:", 6) ? L"open " : L"", host, L" ", realm, NULL) : NULL;
    Question *q = key ? wf_new_question(SIGN_IN, 0, args, LOGIN_WAIT) : NULL;
    if (q) {
        bool again = s->panel->login && !wcscmp(s->panel->login, key);
        q->flags = (again ? AGAIN_ASKED : 0) | (!_wcsnicmp(at, L"https:", 6) || _wcsnicmp(challenge, L"Basic", 5) ? GUARDED : 0);
        q->key = key; key = NULL;
        q->then = login_then;
        const wchar_t *words[] = { host, realm };
        wf_question_once(s, q, words, 2);
    } else CALL(args, LOGIN_CANCEL, (void *, BOOL), TRUE);
    free(key); free(at); free(challenge); free(host); free(realm);
}

// Certificates that Windows does not trust.
enum { CERTIFICATE_STATUS = 3, CERTIFICATE_ADDRESS, CERTIFICATE_ITSELF, CERTIFICATE_ACTION = 7, CERTIFICATE_WAIT, AS_TEXT = 9, ALLOWS = 0, CANCELS = 1 };

static void certificate_then(Slot *s, Question *q, int how, wchar_t *const *with, int count) {
    (void)with; (void)count;
    bool yes = how == SAY_YES;
    for (Held *h = q->held; h; h = h->next) CALL(h->args, CERTIFICATE_ACTION, (void *, int), yes ? ALLOWS : CANCELS);
    if (yes) { s->panel->led = true; wf_trust(s, q->key); } else s->panel->distrusted = true;
}

static const wchar_t *wrong_with(int status) {
    static const wchar_t *const ALL[] = { L"", L"The certificate is for another name.", L"The certificate is out of date.", L"The certificate has an error.", L"The certificate was taken back.", L"Windows does not trust the certificate." };
    return status >= 1 && status <= 5 ? ALL[status] : ALL[3];
}

static wchar_t *key_of(const wchar_t *host, const wchar_t *text) {
    BYTE hash[32];
    wchar_t out[65];
    BCRYPT_ALG_HANDLE sha = NULL;
    bool good = !BCryptOpenAlgorithmProvider(&sha, BCRYPT_SHA256_ALGORITHM, NULL, 0) && !BCryptHash(sha, NULL, 0, (PUCHAR)text, (ULONG)(wcslen(text) * sizeof *text), hash, sizeof hash);
    if (sha) BCryptCloseAlgorithmProvider(sha, 0);
    for (int i = 0; good && i < 32; i++) swprintf(out + 2 * i, 3, L"%02x", hash[i]);
    return good ? wf_join(host, L" ", out, NULL) : NULL;
}

static void certificate(Slot *s, void *sender, void *args, uint32_t data) {
    (void)sender; (void)data;
    int status = 0;
    void *own = NULL;
    CALL(args, CERTIFICATE_STATUS, (void *, int *), &status);
    CALL(args, CERTIFICATE_ITSELF, (void *, void **), &own);
    wchar_t *at = wf_take(args, CERTIFICATE_ADDRESS), *text = wf_take(own, AS_TEXT), *host = at ? wf_host(at) : NULL;
    wchar_t *key = host && text && *text ? key_of(host, text) : NULL;
    bool good = key && wf_trusts(s, key);
    Question *q = key && !good ? wf_new_question(CERTIFICATE, 0, args, CERTIFICATE_WAIT) : NULL;
    if (q) {
        q->key = key; key = NULL;
        q->then = certificate_then;
        const wchar_t *words[] = { host, wrong_with(status) };
        wf_question_once(s, q, words, 2);
    } else CALL(args, CERTIFICATE_ACTION, (void *, int), good ? ALLOWS : CANCELS);
    RELEASE(own);
    free(key); free(at); free(text); free(host);
}

// What a page may use.
enum { PERMISSION_ADDRESS = 3, PERMISSION_KIND, PERMISSION_WAIT = 8, PERMISSION_KEPT = 12, ALLOW = 1, DENY = 2 };
enum { MICROPHONE = 1, CAMERA, GEOLOCATION, DOWNLOADS = 7, AUTOPLAY = 9 };

static void decide(void *args, bool yes) { CALL(args, PERMISSION_STATE, (void *, int), yes ? ALLOW : DENY); }
static void permission_then(Slot *s, Question *q, int how, wchar_t *const *with, int count) {
    (void)with; (void)count;
    (void)s;
    for (Held *h = q->held; h; h = h->next) decide(h->args, how == SAY_YES);
}

static void permission(Slot *s, void *sender, void *args, uint32_t data) {
    (void)sender; (void)data;
    int kind = 0;
    void *wide = NULL;
    CALL(args, PERMISSION_KIND, (void *, int *), &kind);
    // Else WebView2 would remember the answer for always.
    QUERY(args, &PERMISSION_3, &wide);
    if (wide) CALL(wide, PERMISSION_KEPT, (void *, BOOL), FALSE);
    RELEASE(wide);
    // Each download is a question of its own.
    if (kind == DOWNLOADS) { decide(args, true); return; }
    if (kind == AUTOPLAY) return;
    if (kind < MICROPHONE || kind > GEOLOCATION) {
        char line[80];
        snprintf(line, sizeof line, "webferatu: a page may not use this here (WebView2 permission %d)", kind);
        wf_line(s, "warn", line);
        decide(args, false);
        return;
    }
    Question *q = wf_new_question(kind == GEOLOCATION ? PLACE : CAPTURE, kind == CAMERA ? 1 : kind == MICROPHONE ? 2 : 0, args, PERMISSION_WAIT);
    if (!q) { decide(args, false); return; }
    q->then = permission_then;
    wchar_t *site = site_at(args, PERMISSION_ADDRESS), *who = site ? wf_who(s, site, true) : NULL;
    const wchar_t *words[] = { who ? who : L"" };
    if (kind == GEOLOCATION) wf_question(s, q, 0, words, 1); else wf_question_soon(s, q, words[0]);
    free(site); free(who);
}

// A server that wants a certificate of the person goes on without one. Windows would open a list.
static void client(Slot *s, void *sender, void *args, uint32_t data) { enum { HANDLED = 13 }; (void)s; (void)sender; (void)data; CALL(args, HANDLED, (void *, BOOL), TRUE); }

void wf_listen_asks(Slot *s) {
    const struct { int place; WhenCalled f; } all[] = { { VIEW_ON_DIALOG, dialog }, { VIEW_ON_LOGIN, login }, { VIEW_ON_CERTIFICATE, certificate }, { VIEW_ON_PERMISSION, permission }, { VIEW_ON_CLIENT, client } };
    for (size_t i = 0; i < sizeof all / sizeof *all; i++) wf_listen(s->view, all[i].place, s->life, all[i].f);
}
