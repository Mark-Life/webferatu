// The frames of a page, and the worlds of our scripts in them. Chromium tells each world with a name of its own that no other page ever gets.
#include "job.h"
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

enum { MOST_SESSIONS = 60, MOST_FRAMES = 60 };
// `own`: our world in this frame, else that of the page.
typedef struct World { struct World *next; wchar_t *session, *frame, *name; bool own; } World;
typedef struct Text Session;

static void drop_worlds(Slot *s, const wchar_t *session, const wchar_t *name) {
    for (World **at = &s->panel->worlds; *at;) {
        World *w = *at;
        if (wcscmp(w->session, session) || (name && wcscmp(w->name, name))) { at = &w->next; continue; }
        *at = w->next;
        free(w->session); free(w->frame); free(w->name); free(w);
    }
}

void wf_world_came(Slot *s, const wchar_t *session, const wchar_t *json) {
    const wchar_t *context = wf_member(json, L"context"), *more = wf_member(context, L"auxData");
    wchar_t *name = wf_string(wf_member(context, L"name"));
    bool own = name && *wf_world() && !wcscmp(name, wf_world());
    World *w = own || wf_true(wf_member(more, L"isDefault")) ? calloc(1, sizeof *w) : NULL;
    free(name);
    if (!w) return;
    *w = (World){ s->panel->worlds, wf_copy(session), wf_string(wf_member(more, L"frameId")), wf_string(wf_member(context, L"uniqueId")), own };
    if (w->session && w->frame && w->name) { s->panel->worlds = w; return; }
    free(w->session); free(w->frame); free(w->name); free(w);
}
void wf_world_gone(Slot *s, const wchar_t *session, const wchar_t *json) {
    wchar_t *name = wf_string(wf_member(json, L"executionContextUniqueId"));
    if (name) drop_worlds(s, session, name);
    free(name);
}
void wf_worlds_gone(Slot *s, const wchar_t *session, const wchar_t *json) { (void)json; drop_worlds(s, session, NULL); }

void wf_session_came(Slot *s, const wchar_t *session) { wf_remember(&s->panel->sessions, session); }
void wf_session_gone(Slot *s, const wchar_t *in, const wchar_t *json) {
    (void)in;
    wchar_t *session = wf_string(wf_member(json, L"sessionId"));
    for (Session **at = &s->panel->sessions; session && *at; at = &(*at)->next)
        if (!wcscmp((*at)->text, session)) { Session *x = *at; *at = x->next; free(x); break; }
    if (session) drop_worlds(s, session, NULL);
    free(session);
}

void wf_forget_frames(Slot *s) {
    Panel *p = s->panel;
    while (p->worlds) drop_worlds(s, p->worlds->session, NULL);
    while (p->sessions) { Session *x = p->sessions; p->sessions = x->next; free(x); }
    free(p->main_frame);
    p->main_frame = NULL;
}

static void main_frame(Slot *s, void *result, void *json, uint32_t data) {
    (void)result; (void)data;
    wchar_t *id = wf_string(wf_member(wf_member(wf_member(json, L"frameTree"), L"frame"), L"id"));
    if (id) { free(s->panel->main_frame); s->panel->main_frame = id; }
}
void wf_know_page(Slot *s) { wf_tool(s, L"", L"Page.getFrameTree", L"{}", main_frame, 0); }

Frame wf_page(void) { return (Frame){ .session = L"", .up = -1, .k = -1 }; }

double wf_number(const wchar_t *v) { return v ? _wcstod_l(v, NULL, wf_plain()) : 0; }
bool wf_true(const wchar_t *v) { return v && *v == 't'; }

_locale_t wf_plain(void) {
    static _locale_t plain;
    if (!plain) plain = _create_locale(LC_ALL, "C");
    return plain;
}

char *wf_format(const char *format, ...) {
    va_list all, again;
    va_start(all, format);
    va_copy(again, all);
    int len = _vscprintf_l(format, wf_plain(), all);
    char *out = len < 0 ? NULL : malloc((size_t)len + 1);
    if (out) _vsnprintf_l(out, (size_t)len + 1, format, wf_plain(), again);
    va_end(all);
    va_end(again);
    return out;
}

static const wchar_t *id_of(Slot *s, const Frame *f) { return f->id ? f->id : s->panel->main_frame; }
static World *world_in(Slot *s, const Frame *f, bool own) {
    World *w = s->panel->worlds;
    const wchar_t *id = id_of(s, f);
    while (w && (w->own != own || !id || wcscmp(w->session, f->session) || wcscmp(w->frame, id))) w = w->next;
    return w;
}

// A frame where no script has run yet has no world.
static void make_world(Job *j, Slot *s, Call *c, const Frame *f) {
    const wchar_t *id = id_of(s, f);
    wchar_t *with = id ? wf_join(L"{\"frameId\":\"", id, L"\",\"worldName\":\"", wf_world(), L"\"}", NULL) : NULL;
    wf_send(j, c, f->session, L"Page.createIsolatedWorld", with);
    free(with);
}

// Not `callFunctionOn`: that is always the work of a click.
static void send_script(Job *j, Call *c, const Frame *f, const World *w, const char *js, const char *first, bool click) {
    char *all = wf_format("(async(%s)=>{%s})()", first, js);
    wchar_t *before = w ? wf_join(L"{\"awaitPromise\":true,\"returnByValue\":true,\"userGesture\":", click ? L"true" : L"false", L",\"silent\":true,\"uniqueContextId\":\"", w->name, L"\",\"expression\":", NULL) : NULL;
    wchar_t *with = all && before ? wf_quoted(before, (const uint8_t *)all, strlen(all), L"}") : NULL;
    wf_send(j, c, f->session, L"Runtime.evaluate", with);
    free(with); free(before); free(all);
}

static wchar_t *value_of(Call *c) {
    const wchar_t *v = wf_member(c->json, L"exceptionDetails") ? NULL : wf_member(wf_member(c->json, L"result"), L"value");
    wchar_t *out = v ? wf_copy(v) : NULL;
    wf_forget_call(c);
    return out;
}

static wchar_t *run_in(Job *j, Slot *s, const Frame *f, bool own, bool click, const char *js, const char *first, double until) {
    Call c;
    if (own && !world_in(s, f, own)) { make_world(j, s, &c, f); wf_wait_for(j, &c, 1, until); wf_forget_call(&c); }
    if (!wf_goes_on(j)) return NULL;
    World *w = world_in(s, f, own);
    if (!w) return NULL;
    send_script(j, &c, f, w, js, first, click);
    wf_wait_for(j, &c, 1, until);
    return value_of(&c);
}
wchar_t *wf_in(Job *j, Slot *s, const Frame *f, const char *js, const char *first, double until) { return run_in(j, s, f, true, false, js, first, until); }
wchar_t *wf_by_click(Job *j, Slot *s, const Frame *f, const char *js, const char *first, double until) { return run_in(j, s, f, true, true, js, first, until); }
wchar_t *wf_in_page(Job *j, Slot *s, const Frame *f, const char *js, const char *first, double until) { return run_in(j, s, f, false, false, js, first, until); }

// `id` of the frame around each, until all are known.
typedef struct { Frames frames; wchar_t *around[MOST_FRAMES]; } Found;
static void read_tree(Found *f, const wchar_t *session, const wchar_t *tree) {
    const wchar_t *frame = wf_member(tree, L"frame");
    if (!frame || f->frames.count == MOST_FRAMES) return;
    wchar_t *at = wf_string(wf_member(frame, L"url")), *behind = wf_string(wf_member(frame, L"urlFragment"));
    f->around[f->frames.count] = wf_string(wf_member(frame, L"parentId"));
    f->frames.all[f->frames.count++] = (Frame){ wf_copy(session), wf_string(wf_member(frame, L"id")), wf_join(at ? at : L"", behind ? behind : L"", NULL), wf_string(wf_member(frame, L"securityOrigin")), -1, -1, 0 };
    free(at); free(behind);
    for (const wchar_t *c = wf_first(wf_member(tree, L"childFrames")); c; c = wf_next(c)) read_tree(f, session, c);
}

static int by_id(Frames f, const wchar_t *id) {
    for (int i = 0; id && i < f.count; i++) if (f.all[i].id && !wcscmp(f.all[i].id, id)) return i;
    return -1;
}

static void ask_trees(Job *j, Slot *s, Found *f, double until) {
    Call all[MOST_SESSIONS];
    wchar_t *sessions[MOST_SESSIONS] = { wf_copy(L"") };
    int n = 1;
    for (Session *x = s->panel->sessions; x && n < MOST_SESSIONS; x = x->next) sessions[n++] = wf_copy(x->text);
    for (int i = 0; i < n; i++) wf_send(j, &all[i], sessions[i], L"Page.getFrameTree", L"{}");
    wf_wait_for(j, all, n, until);
    for (int i = 0; i < n; i++) { read_tree(f, sessions[i], wf_member(all[i].json, L"frameTree")); wf_forget_call(&all[i]); free(sessions[i]); }
}

// Each frame knows its own number: the page around it cannot tell it another one.
static const char NUMBER_JS[] = "for(let k=0;k<parent.length;k++)if(parent[k]===self)return [k,parent.length]";

Frames wf_frames(Job *j, Slot *s, double until) {
    Found f = { { calloc(MOST_FRAMES, sizeof(Frame)), 0 }, { NULL } };
    double soon = fmin(until, wf_now() + 1.5);
    if (!f.frames.all) return f.frames;
    ask_trees(j, s, &f, soon);
    int n = f.frames.count;
    if (n && wf_goes_on(j) && !*f.frames.all[0].session && f.frames.all[0].id) { free(s->panel->main_frame); s->panel->main_frame = wf_copy(f.frames.all[0].id); }
    for (int i = 0; i < n; i++) { f.frames.all[i].up = by_id(f.frames, f.around[i]); free(f.around[i]); }
    Call all[MOST_FRAMES];
    for (int pass = 0; pass < 2 && wf_goes_on(j); pass++) {
        int sent = 0, whose[MOST_FRAMES];
        for (int i = 1; i < n; i++) {
            World *w = world_in(s, &f.frames.all[i], true);
            if (pass ? !w : !!w) continue;
            if (pass) send_script(j, &all[sent], &f.frames.all[i], w, NUMBER_JS, "", false); else make_world(j, s, &all[sent], &f.frames.all[i]);
            whose[sent++] = i;
        }
        wf_wait_for(j, all, sent, soon);
        for (int i = 0; i < sent; i++) {
            wchar_t *v = value_of(&all[i]);
            const wchar_t *k = pass ? wf_first(v) : NULL;
            if (k) { f.frames.all[whose[i]].k = (int)wf_number(k); f.frames.all[whose[i]].count = (int)wf_number(wf_next(k)); }
            free(v);
        }
    }
    return f.frames;
}

void wf_free_frames(Frames f) {
    for (int i = 0; i < f.count; i++) { free(f.all[i].session); free(f.all[i].id); free(f.all[i].address); free(f.all[i].origin); }
    free(f.all);
}

int wf_child(Frames f, int up, int k, int count) {
    for (int i = 1; i < f.count; i++) if (f.all[i].up == up && f.all[i].k == k && f.all[i].count == count) return i;
    return -1;
}
