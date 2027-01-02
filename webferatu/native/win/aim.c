// What an act is for: the element with a name, or what stands at a place, and if it still is what the agent saw.
#include "hands.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static Act *top_of(Act *a) { return a->of ? a->of : a; }
static const char *truth(bool yes) { return yes ? "true" : "false"; }

static wchar_t *ask(Act *a, const char *js, char *first) { wchar_t *r = wf_in_act(a, js, first); free(first); return r; }

bool wf_find_named(Act *a) {
    Act *top = top_of(a);
    bool gone = false;
    for (int i = 0; i < top->all.count && wf_act_lives(a); i++) {
        a->in = i;
        wchar_t *r = ask(a, HAS_JS, wf_format("id=%s,from=0", a->on));
        bool here = r && !wf_member(r, L"why");
        gone = gone || number(r, L"why") == GONE;
        free(r);
        if (here) return true;
    }
    return wf_act_ends(a, GONE, gone ? "" : "no page here ever had this name: look again");
}

static int place_in(const Act *top, const wchar_t *id) {
    if (!id) return 0;
    for (int i = 0; i < top->all.count; i++) if (top->all.all[i].id && !wcscmp(top->all.all[i].id, id)) return i;
    return -1;
}

// What stands at the place. False when it is something else than before.
static bool same(Act *a) {
    Act *top = top_of(a);
    Rect4 box;
    Frame in = { 0 };
    wchar_t *found = wf_at(a->j, a->s, a->at.x, a->at.y, true, &box, &in, wf_act_until(a));
    char *name = found ? wf_json_of(found, L"name") : NULL;
    bool yes = false;
    if (name && wf_act_lives(a)) {
        if (!strcmp(a->on, "\"\"")) { free(a->on); a->on = wf_format("%s", name); free(a->frame); a->frame = in.id ? wf_copy(in.id) : NULL; }
        a->in = place_in(top, a->frame);
        int now = place_in(top, in.id);
        yes = a->in >= 0 && a->in == now;
        if (yes && strcmp(a->on, name)) {
            wchar_t *r = ask(a, HOLDS_JS, wf_format("id=%s,other=%s,from=0,top=%s", a->on, name, truth(!a->in)));
            yes = wf_true(r);
            free(r);
        }
        if (a->in < 0) a->in = 0;
    }
    free(name); free(found); free(in.session); free(in.id);
    return yes;
}

// Only a number is another one since the person said yes: it is shown once more.
static void numbers(Act *a, const wchar_t *r) {
    Act *top = top_of(a);
    if (!flag(r, L"digits") || !top->allowed || top->anew) return;
    top->anew = true; top->asked = top->allowed = false;
    free(top->must); top->must = NULL;
    if (top->to) { free(top->to->must); top->to->must = NULL; }
}

static wchar_t *ask_plan(Act *a) {
    static const char *const KINDS[] = { "click", "click", "hover", "type", "", "choose", "scroll", "", "right", "drag" };
    Panel *p = a->s->panel;
    uint32_t look = p->looks + 1;
    char read[16];
    snprintf(read, sizeof read, a->fixed ? "-1" : "%u", a->read);
    wchar_t *r = ask(a, PLAN_JS, wf_format("id=%s,from=0,kind='%s',fixed=%s,read=%s,look=%u,must=%s,loose=%s,still=%s,seen=%u,top=%s",
        a->on, a->of ? "drop" : KINDS[a->kind], truth(a->fixed), read, look, a->must ? a->must : "null", truth(a->read > hands(a)->changed), truth(a->still), a->read, truth(!a->in)));
    // What `Gone` says counts as read.
    if (flag(r, L"told") && p->looks < look) p->looks = look;
    numbers(a, r);
    return r;
}

static void keep_must(Act *a, const wchar_t *r) { if (!a->must) a->must = wf_json_of(r, L"must"); }

static bool in_panel(const Act *a, Spot at) { const Slot *s = a->s; return at.x >= 0 && at.y >= 0 && at.x < s->page.w / s->zoom && at.y < s->page.h / s->zoom; }

// The same point, seen from each page around its frame.
static bool outwards(Act *a, Plan *p) {
    const Frames all = top_of(a)->all;
    int own = a->in;
    for (int i = own; all.all[i].up >= 0; i = all.all[i].up) {
        const Frame f = all.all[i];
        a->in = f.up;
        wchar_t *r = ask(a, AROUND_JS, wf_format("from=0,k=%d,count=%d,x=%.9g,y=%.9g,still=%s,top=%s", f.k, f.count, p->at.x, p->at.y, truth(a->still), truth(!f.up)));
        a->in = own;
        if (!r || wf_member(r, L"why") || !wf_act_lives(a)) { wf_act_fails(a, r); free(r); return false; }
        float w = (float)number(r, L"w"), h = (float)number(r, L"h");
        p->at = (Spot){ (float)number(r, L"x"), (float)number(r, L"y") };
        p->box = (Rect4){ p->box.x * w, p->box.y * h, p->box.w * w, p->box.h * h };
        free(r);
    }
    return true;
}

static bool place(Act *a, Plan *p) {
    p->r = ask_plan(a);
    if (!p->r || wf_member(p->r, L"why") || !wf_act_lives(a)) return wf_act_fails(a, p->r);
    if (a->fixed) { keep_must(a, p->r); p->at = a->at; p->box = (Rect4){ a->at.x - 8, a->at.y - 8, 16, 16 }; return true; }
    if (a->kind == SCROLL) return true;
    const wchar_t *b = wf_first(wf_member(p->r, L"box"));
    float box[4] = { 0 };
    for (int i = 0; i < 4 && b; i++, b = wf_next(b)) box[i] = (float)wf_number(b);
    p->at = (Spot){ (float)number(p->r, L"x"), (float)number(p->r, L"y") };
    p->box = (Rect4){ box[0], box[1], box[2], box[3] };
    if (!outwards(a, p)) return false;
    p->box.x += p->at.x; p->box.y += p->at.y;
    return in_panel(a, p->at) || wf_act_ends(a, OUTSIDE, "it is out of sight");
}

bool wf_plan(Act *a, Plan *p) {
    free(p->r);
    p->r = NULL;
    if (!wf_act_lives(a)) return false;
    if (!a->fixed) return place(a, p);
    if (!in_panel(a, a->at)) return wf_act_ends(a, OUTSIDE, "this is not in the panel");
    if (same(a)) return place(a, p);
    return wf_act_ends(a, GONE, strcmp(a->on, "\"\"") ? "something else stands there now" : "nothing stands there");
}

// An act for a place means what stands there when it is asked for, not what the acts before it bring there.
static Act *still_there(Slot *s, uint32_t ticket, bool end) {
    Act *a = s->panel->hands ? s->panel->hands->all : NULL;
    while (a && a->ticket != ticket) a = a->next;
    return a && end ? a->to : a;
}

typedef struct { uint32_t ticket; bool end; Act copy; } Pin;
static void pin(Job *j, Slot *s, void *with) {
    Pin *o = with;
    Act *a = &o->copy;
    a->j = j; a->began = wf_now();
    a->on = wf_format("\"\"");
    a->all = wf_frames(j, s, wf_act_until(a));
    wchar_t *r = a->on && wf_goes_on(j) && same(a) ? ask_plan(a) : NULL;
    Act *to = wf_goes_on(j) ? still_there(s, o->ticket, o->end) : NULL;
    if (to && strcmp(a->on, "\"\"") && !strcmp(to->on, "\"\"")) {
        char *on = to->on;
        to->on = a->on; a->on = on;
        free(to->frame);
        to->frame = a->frame; a->frame = NULL;
    }
    if (to && r && !to->must) to->must = wf_json_of(r, L"must");
    free(r); free(a->on); free(a->frame);
    wf_free_frames(a->all);
}

static void pin_one(Slot *s, const Act *a, uint32_t ticket, bool end) {
    Panel *p = s->panel;
    if (!a || !a->fixed || a->read < p->first || p->loading || s->veiled || !p->alive || wf_stands_still(s) || !s->zoom || !in_panel(a, a->at)) return;
    Pin *o = calloc(1, sizeof *o);
    if (!o) return;
    o->ticket = ticket; o->end = end;
    o->copy = (Act){ .s = s, .ticket = ticket, .kind = a->kind, .at = a->at, .read = a->read, .fixed = true };
    wf_job(s, pin, o);
}
void wf_pin(Slot *s, const Act *a) { pin_one(s, a, a->ticket, false); pin_one(s, a->to, a->ticket, true); }

static void guard_in(Job *j, Slot *s, const Frame *f, const char *id, bool on, bool drags, bool top, double until) {
    char *first = wf_format("on=%s,drags=%s", truth(on), truth(drags)), *own = wf_format("on=%s,drags=%s,id=%s,from=0,top=%s", truth(on), truth(drags), id, truth(top));
    if (first) free(wf_in_page(j, s, f, PICKERS_JS, first, until));
    if (own) free(wf_in(j, s, f, GUARD_JS, own, until));
    free(first); free(own);
}

static void remember(Hands *h, const Frame *f) {
    enum { MOST = 60 };
    for (int i = 0; i < h->guarded.count; i++) if (f->id && h->guarded.all[i].id && !wcscmp(h->guarded.all[i].id, f->id)) return;
    if (!h->guarded.all) h->guarded.all = calloc(MOST, sizeof(Frame));
    if (!h->guarded.all || h->guarded.count == MOST) return;
    h->guarded.all[h->guarded.count++] = (Frame){ .session = wf_copy(f->session), .id = f->id ? wf_copy(f->id) : NULL, .up = f->up, .k = f->k, .count = f->count };
}

// In the frame of the act and in those around it.
bool wf_guard(Act *a, const char *id) {
    Hands *h = hands(a);
    wf_catch_drags(a->s, true);
    for (int i = a->in, first = 1; i >= 0 && wf_act_lives(a); i = a->all.all[i].up, first = 0) {
        remember(h, &a->all.all[i]);
        guard_in(a->j, a->s, &a->all.all[i], first ? id : "''", true, a->kind == DRAG, !i, wf_act_until(a));
    }
    return wf_act_pause(a, 0);
}

void wf_unguard(Job *j, Slot *s) {
    Hands *h = s->panel->hands;
    Frames all = h->guarded;
    h->guarded = (Frames){ 0 };
    wf_catch_drags(s, false);
    for (int i = 0; i < all.count && wf_goes_on(j); i++) guard_in(j, s, &all.all[i], "''", false, false, false, wf_now() + 1);
    wf_free_frames(all);
}

static float between(float a, float b, double k) { return a + (b - a) * (float)k; }
void wf_step(Slot *s) {
    Hands *h = s->panel->hands;
    if (!h->shown || h->stands) return;
    double k = fmin(fmax((wf_now() - h->left) / GLIDE, 0), 1), e = k * k * (3 - 2 * k);
    const Rect4 a = h->box_from, b = h->box_to, now = { between(a.x, b.x, e), between(a.y, b.y, e), between(a.w, b.w, e), between(a.h, b.h, e) };
    h->stands = k == 1;
    wf_ghost(s, &now, between(h->from.x, h->to.x, e), between(h->from.y, h->to.y, e));
}

void wf_show(Act *a, const Plan *p) {
    Slot *s = a->s;
    Hands *h = hands(a);
    if (!wf_act_lives(a)) return;
    const float wide = s->page.w / s->zoom, high = s->page.h / s->zoom, air = 1 / s->zoom;
    const Outline *o = &s->panel->ghost;
    h->from = h->shown ? (Spot){ o->x, o->y } : (Spot){ wide / 2, high / 2 };
    h->box_from = h->shown ? o->at : (Rect4){ wide / 2, high / 2, 0, 0 };
    h->to = p->at;
    h->box_to = (Rect4){ p->box.x - air, p->box.y - air, p->box.w + 2 * air, p->box.h + 2 * air };
    h->left = wf_now();
    h->shown = true; h->stands = false;
    wf_step(s);
}

bool wf_glide(Act *a) {
    for (double until = wf_now() + GLIDE + 0.05; wf_now() < until;) if (!wf_act_pause(a, 0.015)) return false;
    return true;
}
