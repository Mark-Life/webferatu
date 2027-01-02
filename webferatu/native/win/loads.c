// What a page that nobody sees asks the web for, also in its frames and workers. And what did not come.
#include "win.h"
#include <objbase.h>
#include <stdlib.h>
#include <string.h>

static const IID EVENT_2 = { 0x2dc4959d, 0x1494, 0x4393, { 0x95, 0xba, 0xbe, 0xa4, 0xcb, 0x9e, 0xbd, 0x1b } };
enum { MOST_MISSING = 200, LONGEST_MISSING = 2000 };

typedef struct Load { struct Load *next; wchar_t *id, *frame, *session; char *address; ULONGLONG heard; uint32_t patience; ULONGLONG began; } Load;
typedef struct Text { struct Text *next; char text[]; } Text;

static void moved(Slot *s) { s->traffic++; s->moved = GetTickCount64(); }

static void drop(Slot *s, Load **at) {
    Load *x = *at;
    *at = x->next;
    moved(s);
    free(x->id); free(x->frame); free(x->session); free(x->address); free(x);
}

static Load **find(Slot *s, const wchar_t *id) {
    Load **at = &s->loads;
    while (*at && (!id || wcscmp((*at)->id, id))) at = &(*at)->next;
    return at;
}

// Not in the middle of a letter.
static char *cut(const char *text) {
    size_t len = strlen(text);
    bool long_one = len > LONGEST_MISSING;
    if (long_one) for (len = LONGEST_MISSING; len && (text[len] & 0xc0) == 0x80;) len--;
    char *out = malloc(len + 4);
    if (!out) return NULL;
    memcpy(out, text, len);
    strcpy(out + len, long_one ? "..." : "");
    return out;
}

// A page can say this too, as often and as long as it likes. Each is told once.
void wf_missing(Slot *s, const char *what) {
    char *text = s->missing_count < MOST_MISSING ? cut(what) : NULL;
    if (!text) return;
    Text **at = &s->missing;
    while (*at && strcmp((*at)->text, text)) at = &(*at)->next;
    size_t size = strlen(text) + 1;
    if (!*at && (*at = calloc(1, sizeof **at + size))) {
        memcpy((*at)->text, text, size);
        s->missing_count++;
        static const char before[] = "not loaded: ";
        char *line = malloc(sizeof before + size);
        if (line) { strcpy(line, before); strcat(line, text); wf_line(s, "error", line); }
        free(line);
    }
    free(text);
}

// The event of the tools, and which page, frame or worker it is from. The caller frees both.
typedef struct { wchar_t *json, *session; } Told;
static Told told(void *args) {
    enum { EVENT_SESSION = 4 };
    Told t = { 0 };
    void *wide = NULL;
    CALL(args, TOOLS_JSON, (void *, wchar_t **), &t.json);
    if (SUCCEEDED(QUERY(args, &EVENT_2, &wide))) CALL(wide, EVENT_SESSION, (void *, wchar_t **), &t.session);
    RELEASE(wide);
    return t;
}
static void forget(Told t) { CoTaskMemFree(t.json); CoTaskMemFree(t.session); }

// The page itself is no request, and the browser asks for an icon that no tab will show.
static bool from_web(const wchar_t *address) {
    static const wchar_t *const ours[] = { L"http://webferatu.localhost/", L"http://webferatu.localhost/favicon.ico" };
    return address && _wcsnicmp(address, L"data:", 5) && _wcsnicmp(address, L"blob:", 5) && wcscmp(address, ours[0]) && wcscmp(address, ours[1]);
}

// What the browser asks for by itself, as the icon of the site.
static bool for_browser(Slot *s, const wchar_t *json) {
    wchar_t *type = s->panel ? wf_string(wf_member(json, L"type")) : NULL, *by = type ? wf_string(wf_member(wf_member(json, L"initiator"), L"type")) : NULL;
    bool yes = by && !wcscmp(type, L"Other") && !wcscmp(by, L"other");
    free(type); free(by);
    return yes;
}

// A panel can stay open for days, and not each load tells its end.
static void drop_old(Slot *s) {
    enum { LONG_AGO = 300000 };
    while (s->loads && GetTickCount64() - s->loads->began > LONG_AGO) drop(s, &s->loads);
}

// A request older than that is one that stays open.
bool wf_web_rests(Slot *s, double quiet) {
    enum { AT_MOST = 3000 };
    ULONGLONG now = GetTickCount64();
    for (Load *x = s->loads; x; x = x->next) if (now - x->began < AT_MOST) return false;
    return (double)(now - s->moved) > quiet * 1000;
}

// A request that is sent on to another address comes again with the same number.
static void sent(Slot *s, void *sender, void *args, uint32_t data) {
    (void)sender; (void)data;
    Told t = told(args);
    wchar_t *id = wf_string(wf_member(t.json, L"requestId")), *address = wf_string(wf_member(wf_member(t.json, L"request"), L"url"));
    Load **at = find(s, id), *x = id && !*at && from_web(address) && !for_browser(s, t.json) ? calloc(1, sizeof *x) : NULL;
    if (x) {
        char *a = wf_narrow(address);
        *x = (Load){ NULL, id, wf_string(wf_member(t.json, L"frameId")), _wcsdup(t.session ? t.session : L""), cut(a ? a : ""), .began = GetTickCount64() };
        id = NULL;
        *at = x;
        free(a);
    }
    if (from_web(address)) moved(s);
    if (s->panel) drop_old(s);
    free(id); free(address);
    forget(t);
}

// Chromium does not tell the end of an answer that the page does not read, as in `fetch(u).then(r => r.ok)`, nor of a sound that it loads in parts.
// So one is over when nothing more of it came for so many ms. One without a length can be written slowly. An event stream stays open.
enum { WITH_LENGTH = 1000, WITHOUT = 3000 };
static void answered(Load *x, const wchar_t *json) {
    const wchar_t *headers = wf_member(wf_member(json, L"response"), L"headers"), *type = wf_member(json, L"type");
    bool length = wf_member(headers, L"Content-Length") || wf_member(headers, L"content-length");
    x->heard = GetTickCount64();
    x->patience = type && !wcsncmp(type, L"\"EventSource\"", 13) ? 0 : length ? WITH_LENGTH : WITHOUT;
}

static bool waits(const Load *x) { return !x->patience || GetTickCount64() - x->heard < x->patience; }
bool wf_asks(Slot *s) {
    for (Load *x = s->loads; x; x = x->next) if (waits(x)) return true;
    return false;
}

enum { FINISHED, FAILED_LOAD, ANSWERED, PART };
static void went_on(Slot *s, void *sender, void *args, uint32_t what) {
    (void)sender;
    Told t = told(args);
    wchar_t *id = wf_string(wf_member(t.json, L"requestId"));
    Load **at = find(s, id);
    if (*at) {
        const wchar_t *canceled = wf_member(t.json, L"canceled"), *status = wf_member(wf_member(t.json, L"response"), L"status");
        bool lost = what == FAILED_LOAD ? !canceled || *canceled != 't' : what == ANSWERED && status && wcstol(status, NULL, 10) >= 400;
        if (lost && (*at)->address) wf_missing(s, (*at)->address);
        if (what == ANSWERED) answered(*at, t.json);
        if (what == PART) (*at)->heard = GetTickCount64();
        if (what == FINISHED || what == FAILED_LOAD) drop(s, at);
    }
    free(id);
    forget(t);
}

static void drop_all(Slot *s, const wchar_t *frame, const wchar_t *session) {
    for (Load **at = &s->loads; *at;) {
        bool gone = (frame && (*at)->frame && !wcscmp((*at)->frame, frame)) || (session && (*at)->session && !wcscmp((*at)->session, session));
        if (gone) drop(s, at); else at = &(*at)->next;
    }
}

static void frame_gone(Slot *s, void *sender, void *args, uint32_t data) {
    (void)sender; (void)data;
    Told t = told(args);
    wchar_t *frame = wf_string(wf_member(t.json, L"frameId")), *why = wf_string(wf_member(t.json, L"reason"));
    if (frame && !(why && !wcscmp(why, L"swap"))) drop_all(s, frame, NULL);
    free(frame); free(why);
    forget(t);
}

static void worker_gone(Slot *s, void *sender, void *args, uint32_t data) {
    (void)sender; (void)data;
    Told t = told(args);
    wchar_t *session = wf_string(wf_member(t.json, L"sessionId"));
    if (session) drop_all(s, NULL, session);
    free(session);
    forget(t);
}

void wf_hear_tool(Slot *s, const wchar_t *name, WhenCalled f, uint32_t data) {
    void *event = NULL, *w = wf_when(s->life, f, data);
    int64_t token;
    CALL(s->view, VIEW_TOOLS_EVENT, (void *, const wchar_t *, void **), name, &event);
    if (event && w) CALL(event, TOOLS_ON, (void *, void *, int64_t *), w, &token);
    RELEASE(event);
    RELEASE(w);
}

void wf_follow_loads(Slot *s) {
    wf_hear_tool(s, L"Network.requestWillBeSent", sent, 0);
    wf_hear_tool(s, L"Network.loadingFinished", went_on, FINISHED);
    wf_hear_tool(s, L"Network.loadingFailed", went_on, FAILED_LOAD);
    wf_hear_tool(s, L"Network.responseReceived", went_on, ANSWERED);
    if (!s->panel) wf_hear_tool(s, L"Network.dataReceived", went_on, PART);
    wf_hear_tool(s, L"Page.frameDetached", frame_gone, 0);
    wf_hear_tool(s, L"Target.detachedFromTarget", worker_gone, 0);
    if (!s->panel) CALL(s->view, VIEW_TOOLS, (void *, const wchar_t *, const wchar_t *, void *), L"Network.enable", L"{}", NULL);
}

void wf_tell_open(Slot *s) {
    int n = 0;
    for (Load *x = s->loads; x && n < MOST_MISSING; x = x->next) if (waits(x) && ++n && x->address) wf_line(s, "open", x->address);
}

void wf_forget_missing(Slot *s) {
    while (s->missing) { Text *x = s->missing; s->missing = x->next; free(x); }
    s->missing_count = 0;
}

void wf_forget_loads(Slot *s) {
    while (s->loads) drop(s, &s->loads);
    wf_forget_missing(s);
}
