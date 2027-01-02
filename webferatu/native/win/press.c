// How an act comes into the page, and what came of it.
#include "hands.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static void got(Slot *s, void *result, void *json, uint32_t what) {
    (void)result; (void)json;
    Hands *h = s->panel ? s->panel->hands : NULL;
    if (!h || what >> 1 != (h->turn & 0x7fffffff)) return;
    if (h->owed) h->owed--;
    // The menu of a right click comes some time after the page has handled it.
    if (what & 1) h->menu = wf_now() + MENU;
}
static void send_event(Slot *s, const wchar_t *name, const wchar_t *json, bool right) {
    Hands *h = s->panel->hands;
    h->owed++;
    wf_tool(s, L"", name, json, got, h->turn << 1 | right);
}

static void mouse(Slot *s, const wchar_t *type, Spot at, int button, bool down, int clicks) {
    wchar_t json[300];
    static const wchar_t *const NAMES[] = { L"none", L"left", L"right" };
    _snwprintf_l(json, 300, L"{\"type\":\"%ls\",\"x\":%.3f,\"y\":%.3f,\"button\":\"%ls\",\"buttons\":%d,\"clickCount\":%d,\"pointerType\":\"mouse\"}", wf_plain(), type, at.x, at.y, NAMES[button], down ? button : 0, clicks);
    send_event(s, L"Input.dispatchMouseEvent", json, button == RIGHT_BUTTON);
}
void wf_mouse_to(Slot *s, Spot at, bool down) { mouse(s, L"mouseMoved", at, down ? LEFT_BUTTON : 0, down, 0); }
void wf_button(Slot *s, Spot at, int button, bool down, int clicks) { mouse(s, down ? L"mousePressed" : L"mouseReleased", at, button, down, clicks); }
void wf_key(Slot *s, const wchar_t *json) { send_event(s, L"Input.dispatchKeyEvent", json, false); }

bool wf_handled(Act *a, double most) {
    Hands *h = hands(a);
    for (double since = wf_now(); (h->owed || wf_now() < h->menu) && !wf_stands_still(a->s) && wf_now() - since < most;) if (!wf_act_pause(a, 0.01)) return false;
    return wf_act_pause(a, 0);
}

void wf_counts(Slot *s) {
    s->clicked = s->active = GetTickCount64();
    s->panel->spent = 0;
    wf_listens_again(s);
}

void wf_catch_drags(Slot *s, bool on) {
    Hands *h = s->panel->hands;
    if (h->catches == on) return;
    h->catches = on;
    wf_tool(s, L"", L"Input.setInterceptDrags", on ? L"{\"enabled\":true}" : L"{\"enabled\":false}", NULL, 0);
}

// Chromium would hold on to it, and hear no mouse.
void wf_drag_caught(Slot *s, const wchar_t *session, const wchar_t *json) {
    (void)session;
    wchar_t *data = wf_value(wf_member(json, L"data")), *all = data ? wf_join(L"{\"type\":\"dragCancel\",\"x\":0,\"y\":0,\"data\":", data, L"}", NULL) : NULL;
    if (all) wf_tool(s, L"", L"Input.dispatchDragEvent", all, NULL, 0);
    free(data); free(all);
    wf_agent_opened(s);
}

static bool go_on(Act *a) {
    bool good = true;
    if (a->kind == TYPE) good = wf_script(a, TYPE_JS, wf_format("id=%s,text=%s,add=%s,from=0", a->on, a->text, a->a ? "true" : "false"));
    if (a->kind == CHOOSE) good = wf_script(a, CHOOSE_JS, wf_format("id=%s,text=%s,from=0", a->on, a->text));
    if (a->kind == HOVER) good = wf_script(a, HOVER_JS, wf_format("id=%s,from=0", a->on));
    return good && wf_settle(a, wf_now());
}

static bool click(Act *a, Spot at) {
    int button = a->kind == RIGHT ? RIGHT_BUTTON : LEFT_BUTTON;
    wf_counts(a->s);
    if (a->kind != TYPE) wf_press_begins(a);
    if (a->kind == RIGHT) hands(a)->right = wf_now();
    for (int n = 1; n <= (a->kind == TWICE ? 2 : 1); n++) { wf_button(a->s, at, button, true, n); wf_button(a->s, at, button, false, n); }
    return wf_handled(a, AT_MOST);
}

static bool asked(Act *a, const Plan *p) {
    char *as = wf_text_of(p->r, L"as"), *must = wf_json_of(p->r, L"must");
    bool yes = wf_act_asks(a, p->r, as, must);
    free(as); free(must);
    return yes;
}

static bool use(Act *a, Plan *p) {
    if (!wf_plan(a, p)) return false;
    if (a->kind == SCROLL) return !asked(a, p) && wf_script(a, SCROLL_JS, wf_format("id=%s,right=%.9g,down=%.9g,from=0", a->on, a->a, a->b)) && wf_settle(a, wf_now());
    wf_show(a, p);
    if (!wf_glide(a) || !wf_guard(a, a->on)) return false;
    // It may have moved meanwhile.
    if (!wf_plan(a, p)) return false;
    wf_show(a, p);
    if (asked(a, p)) return false;
    if (a->kind == HOVER) wf_press_begins(a);
    wf_mouse_to(a->s, p->at, false);
    if (!wf_handled(a, AT_LEAST)) return false;
    if (a->kind == HOVER || a->kind == CHOOSE) return go_on(a);
    // The mouse may have brought something up there.
    if (!wf_plan(a, p) || asked(a, p)) return false;
    return (flag(p->r, L"own") || click(a, p->at)) && go_on(a);
}
bool wf_use(Act *a) { Plan p = { 0 }; bool good = use(a, &p); free(p.r); return good; }

// Takes `with`. The page may ask the person something, and wait for that.
bool wf_script(Act *a, const char *js, const char *with) {
    if (!a->pressed) wf_press_begins(a);
    double until = fmin(wf_now() + AT_MOST, wf_act_until(a));
    const Frame *f = a->in < a->all.count ? &a->all.all[a->in] : NULL;
    // A choice is the click of a person, also for the page: it may add a place to the history then.
    wchar_t *r = !f || !with ? NULL : a->kind == CHOOSE ? wf_by_click(a->j, a->s, f, js, with, until) : wf_in(a->j, a->s, f, js, with, until);
    bool no = wf_member(r, L"why");
    if (no) wf_act_fails(a, r);
    free(r); free((char *)with);
    return !no && wf_act_lives(a);
}

static bool quiet(Slot *s, double since) { return !s->panel->loading && !s->panel->expects && wf_now() - since > AT_LEAST && wf_web_rests(s, QUIET); }
static bool goes(Slot *s) { return s->panel->loading || s->panel->expects; }
static char *same_words(const Act *a) { return wf_format("%s", a->before ? a->before : ""); }

// True: the act has its answer.
static bool refused(Act *a, const wchar_t *r) {
    char *hit = wf_text_of(r, L"hit");
    bool press = a->kind == CLICK || a->kind == TWICE || a->kind == RIGHT;
    if (a->shut || flag(r, L"shut")) wf_act_ends(a, CANNOT, "it opens a menu or a window of " WF_SYSTEM ": that was stopped");
    else if (hit && *hit && press) wf_act_ends(a, COVERED, hit);
    else if (flag(r, L"nodrop")) wf_act_ends(a, CANNOT, "nothing takes it there");
    free(hit);
    return a->over;
}

// What came of it. The page gets a moment to change.
bool wf_settle(Act *a, double since) {
    Slot *s = a->s;
    for (;;) {
        while (!wf_stands_still(s) && !quiet(s, since) && wf_now() - since < AT_MOST) if (!wf_act_pause(a, EVERY)) return false;
        if (!wf_act_lives(a)) return false;
        if (wf_stands_still(s) || s->veiled) return wf_act_done(a, same_words(a), 0);
        // No frame of the page before would answer.
        wchar_t *r = s->panel->first == a->first ? wf_in_act(a, CAME_JS, "") : NULL;
        bool unused = a->kind == RIGHT && flag(r, L"unused"), heard = !r || flag(r, L"heard");
        a->unused = a->unused || (a->kind == KEYS && flag(r, L"left"));
        bool over = !wf_act_lives(a) || refused(a, r);
        free(r);
        if (over) return false;
        if (wf_stands_still(s)) return wf_act_done(a, same_words(a), 0);
        if (a->kind == KEYS && !heard) {
            if (wf_now() - since >= AT_MOST) return wf_act_ends(a, CANNOT, "the page did not get this key");
            if (!wf_act_pause(a, EVERY)) return false;
            continue;
        }
        uint32_t look = ++s->panel->looks;
        char *words = wf_words(a->j, s, look, NULL, wf_act_until(a));
        if (!wf_act_lives(a) || !wf_act_pause(a, 0)) { free(words); return false; }
        // Another page was on its way while this one was read.
        if (goes(s) && wf_now() - since < AT_MOST) { free(words); continue; }
        const char *idle = unused ? "the page has no menu of its own there" : a->unused ? "the page shows no sign of using this key" : NULL;
        bool other = s->panel->first != a->first || (a->address && s->panel->here && wcscmp(a->address, s->panel->here));
        if (idle && !other && words && a->before && !strcmp(words, a->before)) { free(words); return wf_act_ends(a, CANNOT, idle); }
        return wf_act_done(a, words && !wf_stands_still(s) ? words : (free(words), same_words(a)), words ? look : 0);
    }
}

// True: it is so. `ends`: nobody can know.
static bool is_so(Act *a) {
    Slot *s = a->s;
    Panel *p = s->panel;
    char *text = a->key ? wf_narrow(a->key) : NULL;
    bool yes = false;
    switch ((int)a->at.x) {
        case IS_QUIET: yes = quiet(s, a->began); break;
        case AT_ADDRESS: yes = !p->loading && !p->expects && !p->trouble && p->here && a->key && wcsstr(p->here, a->key); break;
        case HAS_TEXT: {
            char *words = wf_stands_still(s) || !p->alive ? NULL : wf_words(a->j, s, 0, NULL, fmin(wf_now() + AT_MOST, wf_act_until(a)));
            yes = words && text && strstr(words, text);
            free(words);
            break;
        }
        default: {
            Frame page = wf_page();
            char *first = wf_format("from=0,text=%s", a->text);
            wchar_t *r = first && !wf_stands_still(s) && p->alive ? wf_in(a->j, s, &page, THERE_JS, first, fmin(wf_now() + AT_MOST, wf_act_until(a))) : NULL;
            if (wf_member(r, L"why")) wf_act_fails(a, r);
            yes = flag(r, L"there");
            free(r); free(first);
        }
    }
    free(text);
    return yes;
}
bool wf_wait_act(Act *a) {
    while (wf_act_lives(a)) {
        if (is_so(a)) return wf_settle(a, 0);
        if (wf_now() - a->began > a->a) return wf_act_ends(a, LATE, "");
        if (!wf_act_pause(a, LOOKS)) return false;
    }
    return false;
}
