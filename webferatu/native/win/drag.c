// An agent drags: the button goes down at one place, moves as a hand does, and comes up at another.
#include "hands.h"
#include <math.h>
#include <stdlib.h>

enum { MOVES = 12, RESTS = 3 };
static const double STEP = 0.02;
typedef struct { Plan from, to; char *as; } Both;

static void clear(Both *b) { free(b->from.r); free(b->to.r); free(b->as); *b = (Both){ 0 }; }

// To bring one end into view can move the other one out of it: so the first one is asked again, and stays where it is.
static bool both(Act *a, Both *b) {
    clear(b);
    if (!wf_plan(a, &b->from) || !wf_plan(a->to, &b->to)) return false;
    wchar_t *here = NULL;
    char *first = wf_format("id=%s,from=0", a->to->on);
    here = wf_in_act(a, HAS_JS, first);
    bool apart = !here || wf_member(here, L"why");
    free(here); free(first);
    if (apart && wf_act_lives(a)) return wf_act_ends(a, CANNOT, "it cannot go from one frame to another");
    a->still = true;
    bool good = wf_act_lives(a) && wf_plan(a, &b->from);
    a->still = false;
    if (!good) return false;
    const wchar_t *during = wf_member(b->to.r, L"during");
    char *one = wf_text_of(b->from.r, L"as"), *two = wf_text_of(b->to.r, L"as"), *says = during ? wf_text_of(during, L"say") : NULL;
    b->as = says ? wf_format("%s to %s, which then says %s", one ? one : "", two ? two : "", says) : wf_format("%s to %s", one ? one : "", two ? two : "");
    free(one); free(two); free(says);
    free(a->to->during);
    a->to->during = during ? wf_json_of(during, L"now") : NULL;
    return true;
}

static void keep_end(Act *a, const Both *b) { free(a->to->must); a->to->must = wf_json_of(b->to.r, L"must"); }

static bool asked(Act *a, const Both *b) {
    if (!a->asks || a->allowed) return false;
    char *must = wf_json_of(b->from.r, L"must");
    keep_end(a, b);
    bool yes = wf_act_asks(a, b->from.r, b->as, must);
    free(must);
    return yes;
}

// The page that had the press is gone.
static bool other_page(Act *a) {
    if (a->s->panel->first == a->first) return false;
    wf_act_ends(a, GONE, "another page came before the drop: look again");
    return true;
}

static bool came_down(Act *a) {
    wchar_t *r = a->s->panel->first == a->first ? wf_in_act(a, CAME_JS, "") : NULL;
    char *hit = wf_text_of(r, L"hit");
    if (!other_page(a) && wf_act_lives(a)) {
        if (a->shut || flag(r, L"shut")) wf_act_ends(a, CANNOT, "it opens a menu or a window of " WF_SYSTEM ": that was stopped");
        else if (hit && *hit) wf_act_ends(a, COVERED, hit);
    }
    free(hit); free(r);
    return wf_act_lives(a);
}

// A busy page gets the last moves late, and a question to it can go past them. So nothing is dropped before it has them all.
static bool arrives(Act *a) {
    Hands *h = hands(a);
    for (double since = wf_now(); h->owed && a->s->panel->first == a->first && wf_now() - since < AT_MOST;) if (!wf_act_pause(a, STEP)) return false;
    return !other_page(a) && (!h->owed || wf_act_ends(a, NOT_READY, "the page does not answer"));
}

// The page may have brought something else there since the button went down.
static bool release(Act *a, Spot to) {
    Panel *p = a->s->panel;
    uint32_t look = p->looks + 1;
    char *first = wf_format("from=0,id=%s,to=%s,must=%s,told=%s,look=%u,right=%.9g,down=%.9g,top=%s", a->on, a->to->on, a->to->must ? a->to->must : "null", a->to->during ? a->to->during : "null", look, to.x - a->from.x, to.y - a->from.y, a->in ? "false" : "true");
    wchar_t *r = wf_in_act(a, END_JS, first);
    free(first);
    if (!wf_act_lives(a) || other_page(a)) { free(r); return false; }
    if (flag(r, L"told") && p->looks < look) p->looks = look;
    if (!r || wf_member(r, L"why")) { wf_act_fails(r ? a->to : a, r); free(r); return false; }
    free(r);
    if (a->shut) return wf_act_ends(a, CANNOT, "it opens a menu or a window of " WF_SYSTEM ": that was stopped");
    a->down = false;
    wf_press_begins(a);
    wf_button(a->s, to, LEFT_BUTTON, false, 1);
    return wf_handled(a, AT_MOST) && wf_settle(a, wf_now());
}

static bool take(Act *a, const Both *b) {
    Slot *s = a->s;
    const Spot from = b->from.at, to = b->to.at;
    wf_counts(s);
    a->down = true; a->from = from;
    hands(a)->changed = s->panel->looks;
    wf_button(s, from, LEFT_BUTTON, true, 1);
    if (!wf_handled(a, AT_MOST) || !came_down(a)) return false;
    wf_show(a, &b->to);
    for (int i = 1; i <= MOVES + RESTS; i++) {
        float k = fminf((float)i / MOVES, 1);
        if (other_page(a)) return false;
        wf_mouse_to(s, (Spot){ from.x + (to.x - from.x) * k, from.y + (to.y - from.y) * k }, true);
        if (!wf_handled(a, AT_LEAST) || !wf_act_pause(a, STEP)) return false;
    }
    return arrives(a) && release(a, to);
}

static bool drag(Act *a, Both *b) {
    if (!a->to->fixed && !wf_find_named(a->to)) return false;
    if (!both(a, b)) return false;
    wf_show(a, &b->from);
    if (!wf_glide(a) || !wf_guard(a, a->on) || !both(a, b)) return false;
    wf_show(a, &b->from);
    if (asked(a, b)) return false;
    wf_mouse_to(a->s, b->from.at, false);
    if (!wf_handled(a, AT_LEAST) || !both(a, b) || asked(a, b)) return false;
    keep_end(a, b);
    return take(a, b);
}

bool wf_drag(Act *a) {
    Both b = { 0 };
    bool good = a->to && drag(a, &b);
    clear(&b);
    return good;
}

// It ended on its way. So all goes back to where it was; the guard in the page lets no drop and no click come of it.
void wf_drop_back(Act *a) {
    if (!a->down) return;
    a->down = false;
    wf_mouse_to(a->s, a->from, true);
    wf_button(a->s, a->from, LEFT_BUTTON, false, 1);
}
