// An agent uses a page. Its clicks and keys go through the tools of the browser: so the mouse and the keys of the person stay where they are.
// A second pointer shows where. As soon as the person uses the page, all of it ends.
#include "hands.h"
#include <math.h>
#include <stdlib.h>

bool wf_act_lives(const Act *a) {
    const Act *top = a->of ? a->of : a;
    return !top->over && !top->again && wf_goes_on(a->j);
}
double wf_act_until(const Act *a) {
    const Act *top = a->of ? a->of : a;
    return top->began + LIMIT + (top->kind == WAIT ? fmin(fmax(top->a, 0), 1e6) : 0);
}

static void set(char **to, char *taken) { free(*to); *to = taken; }

static bool ends_with(Act *a, int how, const char *say, char *after, uint32_t look) {
    bool where = a->of && how != COVERED && how != NOT_READY;
    Act *top = a->of ? a->of : a;
    if (!wf_act_lives(top)) { free(after); return false; }
    top->over = true; top->how = how; top->look = look;
    set(&top->say, where ? wf_format(*say ? "where it goes: %s" : "where it goes", say) : wf_format("%s", say));
    set(&top->after, after);
    return false;
}
bool wf_act_ends(Act *a, int how, const char *say) { return ends_with(a, how, say, NULL, how == GONE ? a->s->panel->looks : 0); }

// For each wait: at its end every act has an answer.
static bool in_time(Act *a) {
    const Act *top = a->of ? a->of : a;
    if (!wf_act_lives(a)) return false;
    return wf_now() < wf_act_until(a) || (top->pressed ? wf_act_ends(a, DONE, "") : wf_act_ends(a, NOT_READY, "the page does not answer"));
}
static void close_menus(Slot *s) {
    Hands *h = s->panel->hands;
    if (!h->theirs && wf_menus_closed(s)) wf_agent_opened(s);
}
bool wf_act_pause(Act *a, double seconds) { wf_step(a->s); if ((a->of ? a->of : a)->pressed) close_menus(a->s); return wf_pause(a->j, seconds) && in_time(a); }

bool wf_act_fails(Act *a, const wchar_t *r) {
    if (!in_time(a)) return false;
    char *say = wf_text_of(r, L"say");
    int why = (int)number(r, L"why");
    wf_act_ends(a, !r ? NOT_READY : why ? why : GONE, r ? say ? say : "" : "the page does not answer");
    free(say);
    return false;
}

char *wf_text_of(const wchar_t *r, const wchar_t *name) { wchar_t *t = wf_string(wf_member(r, name)); char *out = t ? wf_narrow(t) : NULL; free(t); return out; }
char *wf_json_of(const wchar_t *r, const wchar_t *name) { wchar_t *t = wf_value(wf_member(r, name)); char *out = t ? wf_narrow(t) : NULL; free(t); return out; }

wchar_t *wf_in_act(Act *a, const char *js, const char *first) {
    const Act *top = a->of ? a->of : a;
    return first && a->in < top->all.count ? wf_in(a->j, a->s, &top->all.all[a->in], js, first, wf_act_until(a)) : NULL;
}

bool wf_act_asks(Act *a, const wchar_t *r, const char *as, const char *must) {
    if (!a->asks || a->allowed) return false;
    if (!wf_act_lives(a)) return true;
    const wchar_t *here = a->s->panel->here ? a->s->panel->here : L"";
    const Frame *f = a->in && a->in < a->all.count ? &a->all.all[a->in] : NULL;
    wchar_t *site = wf_site(here), *of_frame = f && f->origin ? wf_site(f->origin) : NULL;
    char *from = site ? wf_narrow(site) : NULL, *inner = of_frame ? wf_narrow(of_frame) : NULL;
    a->asked = true;
    set(&a->must, must ? wf_format("%s", must) : NULL);
    free(a->where);
    a->where = wf_copy(here);
    char *all = wf_format("%s\x1f%s\x1f%s", as ? as : "", from ? from : "", inner ? inner : "");
    wf_note(a->s, WANTS, a->ticket, flag(r, L"secret"), 0, 0, all);
    free(all); free(from); free(inner); free(site); free(of_frame);
    // The person has as much time as they need.
    while (wf_goes_on(a->j) && !a->over && a->asked && !a->allowed) wf_pause(a->j, EVERY);
    if (wf_act_lives(a) && wcscmp(a->where, a->s->panel->here ? a->s->panel->here : L"")) wf_act_ends(a, GONE, "the page has another address now");
    a->began = wf_now();
    a->again = !a->over;
    return true;
}

void wf_press_begins(Act *a) {
    Panel *p = a->s->panel;
    a->pressed = true;
    if (a->kind == CLICK || a->kind == TWICE || a->kind == TYPE) p->strayed = false;
    p->hands->changed = p->looks;
    wf_note(a->s, PRESSED, a->ticket, 0, 0, 0, NULL);
}

// The place in the list of pages: the browser tells it, also when the page does not answer.
static int place_of(Act *a) {
    Call c;
    wf_send(a->j, &c, L"", L"Page.getNavigationHistory", L"{}");
    wf_wait_for(a->j, &c, 1, wf_now() + 1);
    int at = c.json ? (int)number(c.json, L"currentIndex") : -1;
    const wchar_t *e = wf_first(wf_member(c.json, L"entries"));
    for (int i = 0; e && i < at; i++) e = wf_next(e);
    int out = e ? (int)number(e, L"id") : -1;
    wf_forget_call(&c);
    return out;
}

static wchar_t *address_now(Slot *s) {
    const Panel *p = s->panel;
    return wf_copy(p->loading && p->at ? p->at : p->here);
}

static bool has_moved(Act *a) {
    if (!a->address) return false;
    wchar_t *now = address_now(a->s);
    bool other = now && wcscmp(a->address, now);
    free(now);
    if (other) return true;
    int place = place_of(a);
    return place >= 0 && a->place >= 0 && place != a->place;
}

static bool starts(Act *a) {
    Slot *s = a->s;
    Panel *p = s->panel;
    bool waits = a->kind == WAIT;
    for (;;) {
        double now = wf_now();
        if (!wf_act_lives(a)) return false;
        if (now - p->hands->person < PERSON) { if (!wf_act_pause(a, EVERY)) return false; continue; }
        if (wf_stands_still(s)) return wf_act_ends(a, NOT_READY, "the page waits for an answer to its question");
        bool hidden = s->part.w <= 0 || s->part.h <= 0, loads = p->loading || p->expects || !p->open || !p->alive || !(p->here || p->child);
        if (waits) break;
        if (hidden) return wf_act_ends(a, NOT_READY, "the panel is not shown");
        if ((p->trouble && !p->loading) || s->hung) return wf_act_ends(a, NOT_READY, "there is no page");
        if (!loads) break;
        if (now - a->began > LOADS) return wf_act_ends(a, NOT_READY, "the page still loads");
        if (!wf_act_pause(a, EVERY)) return false;
    }
    if (!waits && (a->fixed || !strcmp(a->on, "\"\"")) && a->read < p->first) return wf_act_ends(a, GONE, "you have not seen this page yet: look first");
    a->first = p->first;
    set(&a->before, wf_words(a->j, s, 0, NULL, wf_act_until(a)));
    wf_free_frames(a->all);
    a->all = wf_frames(a->j, s, wf_act_until(a));
    free(a->address);
    a->address = address_now(s);
    a->place = place_of(a);
    return in_time(a);
}

static void do_it(Act *a) {
    a->again = false;
    hands(a)->theirs = false;
    wf_menus_before(a->s);
    if (!starts(a)) return;
    bool named = strcmp(a->on, "\"\"") != 0;
    if (a->kind == WAIT) wf_wait_act(a);
    else if (a->kind == KEYS) wf_press_key(a);
    else if (!a->fixed && named && !wf_find_named(a)) return;
    else if (a->kind == DRAG) wf_drag(a);
    else if (!a->fixed && !named) { if (!wf_act_asks(a, NULL, "", NULL) && wf_script(a, SCROLL_JS, wf_format("id='',right=%.9g,down=%.9g,from=0", a->a, a->b))) wf_settle(a, wf_now()); }
    else wf_use(a);
}

static void free_act(Act *a) {
    if (!a) return;
    free_act(a->to);
    free(a->on); free(a->text); free(a->must); free(a->before); free(a->key); free(a->address); free(a->where); free(a->frame); free(a->during); free(a->say); free(a->after);
    if (!a->of) wf_free_frames(a->all);
    free(a);
}

static void tell(Act *a) {
    Slot *s = a->s;
    bool other = has_moved(a), asks = s->panel->questions != NULL;
    if (!wf_goes_on(a->j)) return;
    char *text = wf_format("%s\x1e%s\x1e%s", a->say ? a->say : "", a->after && a->before ? a->before : "", a->after ? a->after : "");
    hands(a)->all = a->next;
    wf_note(s, DID, a->ticket, a->how, (double)((other ? 1 : 0) | (asks ? 2 : 0) | (uint64_t)a->look << 2), 0, text);
    free(text);
}

// `after`: the words of the page now.
bool wf_act_done(Act *a, char *after, uint32_t look) { return ends_with(a, DONE, "", after, look); }

static void leaves(Slot *s) { s->panel->hands->shown = false; wf_ghost(s, NULL, 0, 0); }

// From the first act on, until nothing of them is left in the page.
static void work(Job *j, Slot *s, void *with) {
    (void)with;
    Hands *h = s->panel->hands;
    h->job = j;
    for (;;) {
        if (h->all && wf_goes_on(j)) {
            Act *a = h->all;
            a->j = j;
            if (a->to) a->to->j = j;
            a->began = wf_now();
            do do_it(a); while (a->again && !a->over && wf_goes_on(j));
            if (wf_goes_on(j)) { wf_drop_back(a); tell(a); }
            // Else who stopped it has taken it out.
            if (h->all == a) h->all = a->next;
            free_act(a);
            wf_halt(j, false);
            h->rests = wf_now();
            continue;
        }
        wf_halt(j, false);
        if (!wf_goes_on(j)) break;
        if (h->owed || wf_now() < h->menu) { wf_step(s); wf_pause(j, EVERY); continue; }
        // At once, as the next click may be one of the person.
        if (h->guarded.count) { wf_unguard(j, s); continue; }
        if (h->on && h->shown && wf_now() - h->rests < LEAVES) { wf_step(s); close_menus(s); wf_pause(j, EVERY); continue; }
        if (h->shown) leaves(s);
        wf_catch_drags(s, false);
        if (!h->all && !h->owed) break;
    }
    h->job = NULL;
}

// What is running is freed by its job.
static void clear(Hands *h) {
    Act *a = h->all;
    if (a && a->j) { a->over = true; wf_drop_back(a); a = a->next; }
    while (a) { Act *next = a->next; free_act(a); a = next; }
    h->all = NULL;
    if (h->job) wf_halt(h->job, true);
}

static void stop(Slot *s) {
    Hands *h = s->panel->hands;
    clear(h);
    leaves(s);
}

void wf_ends_acting(Slot *s) { if (s->panel && s->panel->hands) stop(s); }

void wf_used_by_person(Slot *s) {
    for (Slot *o = wf_slots(); o; o = o->next) if (o != s && o->panel && o->panel->hands) o->panel->hands->theirs = true;
    Hands *h = s->panel ? s->panel->hands : NULL;
    if (!h) return;
    h->person = wf_now();
    if (!h->on) { leaves(s); return; }
    stop(s);
    h->on = false; h->taken = true;
    wf_note(s, TAKEN, 0, 0, 0, 0, NULL);
}

void wf_forget_hands(Slot *s) {
    Hands *h = s->panel ? s->panel->hands : NULL;
    if (!h) return;
    clear(h);
    wf_free_frames(h->guarded);
    free(h);
    s->panel->hands = NULL;
}

void wf_hands_next_page(Slot *s) {
    Hands *h = s->panel->hands;
    if (!h) return;
    h->owed = 0; h->turn++; h->due = false;
    wf_free_frames(h->guarded);
    h->guarded = (Frames){ 0 };
}

bool wf_agent_acts(const Slot *s) { const Hands *h = s->panel ? s->panel->hands : NULL; return h && (h->all || h->owed); }

bool wf_agent_works(const Slot *s) {
    const Hands *h = s->panel ? s->panel->hands : NULL;
    return h && (h->all || h->owed || h->guarded.count || wf_now() < h->menu);
}

bool wf_agent_menu(const Slot *s) { const Hands *h = s->panel ? s->panel->hands : NULL; return h && h->right > h->person; }

void wf_agent_opened(Slot *s) { Hands *h = s->panel->hands; if (h && h->all) h->all->shut = true; }

static Hands *hands_of(Slot *s) {
    if (!s || !s->panel) return NULL;
    if (!s->panel->hands) s->panel->hands = calloc(1, sizeof(Hands));
    return s->panel->hands;
}

static char *quoted(const char *text, size_t len) { wchar_t *w = wf_quoted(L"", (const uint8_t *)text, len, L""); char *out = w ? wf_narrow(w) : NULL; free(w); return out; }

static void add(Slot *s, Hands *h, Act *a) {
    Act **at = &h->all;
    while (*at) at = &(*at)->next;
    *at = a;
    h->on = true;
    wf_pin(s, a);
    if (h->job || wf_job(s, work, NULL)) return;
    h->all = NULL;
    wf_note(s, DID, a->ticket, NOT_READY, 0, 0, "no memory");
    free_act(a);
}

static Act *new_act(Slot *s, uint32_t ticket, uint32_t read, int kind, float x, float y, char *on) {
    Act *a = calloc(1, sizeof *a);
    if (!a || !on) { free(a); free(on); return NULL; }
    a->s = s; a->ticket = ticket; a->read = read; a->kind = kind; a->on = on;
    a->at = (Spot){ x, y };
    a->fixed = !strcmp(on, "\"\"") && x >= 0 && kind != WAIT && kind != KEYS;
    return a;
}

void webferatu_act(uint64_t window, uint32_t n, uint32_t ticket, uint32_t read, uint32_t asks, uint32_t kind, float x, float y, float a, float b, const uint8_t *text, size_t len) {
    enum { BETWEEN = 0x1f };
    Slot *s = wf_find(window, n);
    Hands *h = hands_of(s);
    const char *all = (const char *)text, *cut = len ? memchr(text, BETWEEN, len) : NULL, *more = cut ? cut + 1 : "";
    size_t first = cut ? (size_t)(cut - all) : len, rest = cut ? len - first - 1 : 0;
    if (!h) return;
    if (kind == FIND) { wf_find_words(s, ticket, more, rest, a != 0); return; }
    if (h->taken) return;
    float by = s->zoom > 0 && kind != WAIT ? s->zoom : 1;
    Act *act = new_act(s, ticket, read, (int)kind, x >= 0 ? x / by : x, y >= 0 ? y / by : y, quoted(all, first));
    if (!act) { wf_note(s, DID, ticket, NOT_READY, 0, 0, "no memory"); return; }
    act->a = a; act->b = b;
    act->asks = asks && kind != WAIT;
    act->text = quoted(more, rest);
    act->key = wf_wide(more, rest);
    if (kind == DRAG) {
        act->to = new_act(s, ticket, read, DRAG, a >= 0 ? a / by : a, b >= 0 ? b / by : b, quoted(more, rest));
        if (act->to) act->to->of = act;
    }
    add(s, h, act);
}

void webferatu_allow(uint64_t window, uint32_t n, uint32_t ticket, uint32_t yes) {
    Hands *h = hands_of(wf_find(window, n));
    Act *a = h ? h->all : NULL;
    if (!a || a->ticket != ticket || !a->asked || a->allowed) return;
    if (yes) a->allowed = true; else wf_act_ends(a, REFUSED, "");
}

void webferatu_hands(uint64_t window, uint32_t n, uint32_t how) {
    Slot *s = wf_find(window, n);
    Hands *h = hands_of(s);
    if (!h) return;
    if (how == OFF && h->all) {
        for (Act *a = h->all; a; a = a->next) wf_note(s, DID, a->ticket, a->pressed ? DONE : REFUSED, 0, 0, NULL);
        stop(s);
    }
    if (how != OFF) for (Act *a = h->all; a; a = a->next) a->asks = how == ASKED && a->kind != WAIT;
    h->on = how != OFF; h->taken = false;
    if (how == FREE && h->all && h->all->asked) h->all->allowed = true;
}
