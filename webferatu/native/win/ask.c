// What a page asks. The app answers. Without an answer it is no, and Windows shows nothing.
#include "panel.h"
#include <stdio.h>
#include <stdlib.h>

enum { AT_ONCE = 8, LETTERS = 10000 };
// Seconds until nobody answers any more.
double wf_patience = 300;
static uint32_t numbers;

static bool box(const Question *q) { return q->kind <= LEAVE; }
static bool still(const Panel *p) { for (Question *q = p->questions; q; q = q->next) if (box(q)) return true; return false; }

bool wf_stands_still(Slot *s) {
    for (Slot *o = wf_slots(); o; o = o->next) if (o->panel && !wcscmp(o->panel->profile, s->panel->profile) && still(o->panel)) return true;
    return false;
}

void wf_remember(Text **all, const wchar_t *text) {
    Text *t = text ? malloc(sizeof *t + (wcslen(text) + 1) * sizeof *text) : NULL;
    if (!t) return;
    wcscpy(t->text, text);
    t->next = *all;
    *all = t;
}

static bool among(const Text *t, const wchar_t *text) { for (; t; t = t->next) if (!wcscmp(t->text, text)) return true; return false; }

wchar_t *wf_site(const wchar_t *address) {
    if (!wcsncmp(address, L"blob:", 5)) address += 5;
    const wchar_t *from = wcsstr(address, L"://");
    if (!from) return wf_copy(L"");
    from += 3;
    size_t len = wcscspn(from, L"/?#\\");
    for (size_t i = len; i--;) if (from[i] == '@') { from += i + 1; len -= i + 1; break; }
    wchar_t *host = wf_copy(from), *way = wf_copy(address), *out = NULL;
    if (host && way) { host[len] = 0; *wcsstr(way, L"://") = 0; out = len ? wf_join(way, L"://", host, NULL) : wf_copy(L""); }
    free(host); free(way);
    return out;
}

wchar_t *wf_host(const wchar_t *address) {
    wchar_t *site = wf_site(address), *host = site ? wcsstr(site, L"://") : NULL;
    const wchar_t *port = !host ? NULL : wcsrchr(host + 3, ':'), *close = host ? wcsrchr(host + 3, ']') : NULL;
    bool has = port && (!close || port > close);
    wchar_t *out = host ? wf_join(host + 3, has ? L"" : wcsncmp(site, L"http:", 5) ? L":443" : L":80", NULL) : wf_copy(L"");
    free(site);
    return out;
}

wchar_t *wf_who(Slot *s, const wchar_t *site, bool frame) {
    wchar_t *page = wf_site(s->panel->here ? s->panel->here : L"");
    wchar_t *out = *site || !page || !*page ? wf_copy(site) : wf_join(frame ? L"a frame in " : L"", page, NULL);
    free(page);
    return out;
}

Question *wf_new_question(int kind, uint32_t flags, void *args, int place) {
    Question *q = calloc(1, sizeof *q);
    Held *h = q && args ? calloc(1, sizeof *h) : NULL;
    if (!q || (args && !h)) { free(q); return NULL; }
    q->kind = kind; q->flags = flags; q->held = h;
    if (h) { CALL(args, 1, (void *)); h->args = args; CALL(args, place, (void *, void **), &h->wait); }
    return q;
}

static void finish(Slot *s, Question *q, int how, wchar_t *const *with, int count) {
    if (q->timer) KillTimer(NULL, q->timer);
    if (q->then) q->then(s, q, how, with, count);
    while (q->held) {
        Held *h = q->held;
        q->held = h->next;
        if (h->wait) CALL(h->wait, DEFERRAL_COMPLETE, (void *));
        RELEASE(h->wait); RELEASE(h->args);
        free(h);
    }
    // While it stood still it could not answer us either.
    if (box(q)) for (Slot *o = wf_slots(); o; o = o->next) if (o->panel) o->asked = 0;
    free(q->key); free(q->who);
    free(q);
}

static Question *take(Panel *p, uint32_t n) {
    for (Question **at = &p->questions; *at; at = &(*at)->next) if ((*at)->n == n) { Question *q = *at; *at = q->next; q->next = NULL; return q; }
    return NULL;
}

static void take_out(Panel *p, Question *q) { for (Question **at = &p->questions; *at; at = &(*at)->next) if (*at == q) { *at = q->next; q->next = NULL; return; } }

static void answer(Slot *s, uint32_t n, int how, wchar_t *const *with, int count) {
    Panel *p = s->panel;
    Question *q = take(p, n);
    if (!q) return;
    if (how == SAY_ENOUGH) { p->muted = true; how = SAY_NO; }
    if (how == SAY_NO && q->key) wf_remember(&p->refused, q->key);
    bool stays = q->kind == LEAVE && how == SAY_NO;
    if (stays) p->quiet = false;
    finish(s, q, how, with, count);
    if (stays) wf_stays(s);
}

static void unask(Slot *s, uint32_t n) { if (n) wf_note(s, UNASKED, n, 0, 0, 0, NULL); answer(s, n, SAY_NO, NULL, 0); }

static void unask_from(Slot *s, int first, int last) {
    for (Question *q = s->panel->questions, *next; q; q = next) { next = q->next; if (q->kind >= first && q->kind <= last) unask(s, q->n); }
}

static void CALLBACK comes_due(HWND hwnd, UINT m, UINT_PTR timer, DWORD now) {
    (void)hwnd; (void)m; (void)now;
    KillTimer(NULL, timer);
    for (Slot *s = wf_slots(); s; s = s->next)
        for (Question *q = s->panel ? s->panel->questions : NULL; q; q = q->next) {
            if (q->timer != timer) continue;
            q->timer = 0;
            if (q->n) { unask(s, q->n); return; }
            const wchar_t *words[] = { q->who };
            take_out(s->panel, q);
            wf_question(s, q, 0, words, 1);
            return;
        }
}

static wchar_t *list(const wchar_t *const *words, int count) {
    wchar_t *all = wf_copy(L"");
    for (int i = 0; i < count && all; i++) {
        wchar_t *w = wf_copy(words[i]);
        bool cut = w && wcslen(w) > LETTERS;
        if (cut) w[IS_HIGH_SURROGATE(w[LETTERS - 1]) ? LETTERS - 1 : LETTERS] = 0;
        for (wchar_t *c = w; c && *c; c++) if (*c == 0x1f) *c = ' ';
        wchar_t *more = wf_join(all, i ? L"\x1f" : L"", w ? w : L"", cut ? L"..." : L"", NULL);
        free(w); free(all);
        all = more;
    }
    return all;
}

void wf_question(Slot *s, Question *q, double size, const wchar_t *const *words, int count) {
    if (!q) return;
    Panel *p = s->panel;
    int open = 0;
    for (Question *o = p->questions; o; o = o->next) open++;
    bool no = s->dead || p->clears || p->muted || (q->kind <= PROMPT && (p->quiet || !s->seen));
    if (!no && open >= AT_ONCE) { no = true; wf_line(s, "warn", "webferatu: too many questions at once, so this one got a no"); }
    // Who wants no more questions can still leave.
    if (no) { finish(s, q, q->kind == LEAVE ? SAY_YES : SAY_NO, NULL, 0); return; }
    q->n = ++numbers;
    Question **at = &p->questions;
    while (*at) at = &(*at)->next;
    *at = q;
    wchar_t *all = list(words, count);
    char *text = all ? wf_narrow(all) : NULL;
    wf_note(s, ASKS, q->n, q->kind, q->flags, size, text);
    free(text); free(all);
    q->timer = SetTimer(NULL, 0, (UINT)(wf_patience * 1000), comes_due);
}

void wf_question_soon(Slot *s, Question *q, const wchar_t *who) {
    enum { BOTH_ARE_THERE = 30 };
    if (!q) return;
    Question **at = &s->panel->questions;
    for (; *at; at = &(*at)->next) {
        Question *o = *at;
        if (o->n || wcscmp(o->who, who)) continue;
        o->flags |= q->flags;
        q->held->next = o->held;
        o->held = q->held;
        free(q);
        return;
    }
    q->who = wf_copy(who);
    if (!q->who) { finish(s, q, SAY_NO, NULL, 0); return; }
    *at = q;
    q->timer = SetTimer(NULL, 0, BOTH_ARE_THERE, comes_due);
}

void wf_question_once(Slot *s, Question *q, const wchar_t *const *words, int count) {
    if (!q) return;
    if (!q->key || among(s->panel->refused, q->key)) { finish(s, q, SAY_NO, NULL, 0); return; }
    for (Question *o = s->panel->questions; o; o = o->next) {
        if (!o->key || wcscmp(o->key, q->key)) continue;
        q->held->next = o->held;
        o->held = q->held;
        free(q->key);
        free(q);
        return;
    }
    wf_question(s, q, 0, words, count);
}

// The app sends the page away: what it asked is over, and it may not ask in a dialog again before it goes.
void wf_goes_away(Slot *s, bool stops) {
    if (still(s->panel) && !stops) s->panel->quiet = true;
    unask_from(s, ALERT, FILES);
    unask_from(s, SIGN_IN, PLACE);
    if (!stops) wf_listens_again(s);
}

void wf_listens_again(Slot *s) {
    Panel *p = s->panel;
    p->muted = false;
    while (p->refused) { Text *t = p->refused; p->refused = t->next; free(t); }
}

void wf_page_began(Slot *s) {
    Panel *p = s->panel;
    p->quiet = false;
    free(p->login);
    p->login = NULL;
    unask_from(s, ALERT, FILES);
    unask_from(s, SIGN_IN, PLACE);
}

void wf_browser_ended(Slot *s) { unask_from(s, ALERT, PLACE); }

void wf_load_failed(Slot *s) { unask_from(s, SIGN_IN, CERTIFICATE); }

void wf_ends_asking(Slot *s) {
    Panel *p = s->panel;
    while (p->questions) { Question *q = p->questions; p->questions = q->next; finish(s, q, SAY_NO, NULL, 0); }
    wf_listens_again(s);
}

void webferatu_reply(uint64_t window, uint32_t n, uint32_t question, uint32_t how, const uint8_t *text, size_t len) {
    enum { MOST = 1000 };
    Slot *s = wf_find(window, n);
    if (!s || !s->panel) return;
    wchar_t *with[MOST];
    int count = 0;
    for (size_t from = 0, i = 0; i <= len && count < MOST; i++) {
        if (i < len && text[i]) continue;
        with[count] = wf_wide((const char *)text + from, i - from);
        if (with[count]) count++;
        from = i + 1;
    }
    answer(s, question, (int)how, with, count);
    while (count) free(with[--count]);
}
