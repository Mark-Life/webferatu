// The mouse and the keys: what `ui` heard above the widget, as GTK would have told it.
#define _GNU_SOURCE
#include "panel.h"
#include <stdlib.h>
#include <string.h>

static Object *seat(void) { return gdk_display_get_default_seat(gdk_display_get_default()); }

static uint32_t held;

// `ui` has its own bits for the keys that are down.
static uint32_t keys_down(uint32_t mods) {
    enum { UI_CONTROL = 1, UI_SHIFT = 2, UI_ALT = 4, UI_SUPER = 8 };
    return (mods & UI_CONTROL ? CONTROL : 0) | (mods & UI_SHIFT ? SHIFT : 0) | (mods & UI_ALT ? ALT : 0) | (mods & UI_SUPER ? SUPER : 0);
}

// An agent was the last who touched a page.
static bool by_agent;
static void touched(Page *p) { p->touched = wf_now(); by_agent = false; }
// A button that comes up, or a click that goes on, is not one more.
static void begins(Page *p) { touched(p); if (p->panel) p->panel->spent = false; }

static void *event(Page *p, int type, bool of_keys) {
    Motion *e = gdk_event_new(type);
    e->window = g_object_ref(gtk_widget_get_window(p->view));
    e->sent = 1;
    gdk_event_set_device(e, of_keys ? gdk_seat_get_keyboard(seat()) : gdk_seat_get_pointer(seat()));
    return e;
}

static void give(Page *p, void *e) { gtk_widget_event(p->view, e); gdk_event_free(e); }

static void crossing(Page *p, int type, double x, double y) {
    Crossing *e = event(p, type, false);
    e->time = (uint32_t)wf_now(); e->x = x; e->y = y; e->x_root = x; e->y_root = y; e->state = held;
    give(p, e);
}

void wf_mouse(Page *p, int kind, double x, double y, uint32_t button, uint32_t mods) {
    if (!gtk_widget_get_window(p->view)) return;
    double own = gtk_widget_get_scale_factor(p->view);
    uint32_t state = keys_down(mods);
    x /= own; y /= own;
    p->x = x; p->y = y;
    if (kind == LEAVE) { crossing(p, EV_LEAVE, -1, -1); p->inside = false; return; }
    if (!p->inside) { p->inside = true; crossing(p, EV_ENTER, x, y); }
    if (kind == MOVE) {
        Motion *e = event(p, EV_MOTION, false);
        e->time = (uint32_t)wf_now(); e->x = x; e->y = y; e->x_root = x; e->y_root = y; e->state = state | held;
        give(p, e);
        return;
    }
    uint32_t bit = (uint32_t)BUTTON_1 << (button - 1);
    if (kind == PRESS) begins(p); else touched(p);
    // WebKit counts the clicks itself.
    Button *e = event(p, kind == PRESS ? EV_PRESS : EV_RELEASE, false);
    e->time = (uint32_t)wf_now(); e->x = x; e->y = y; e->x_root = x; e->y_root = y; e->button = button; e->state = state | held;
    give(p, e);
    held = kind == PRESS ? held | bit : held & ~bit;
}

// Where the last move was.
void wf_wheel(Page *p, double right, double down, uint32_t mods) {
    if (!gtk_widget_get_window(p->view)) return;
    Scroll *e = event(p, EV_SCROLL, false);
    e->time = (uint32_t)wf_now(); e->x = p->x; e->y = p->y; e->x_root = e->x; e->y_root = e->y; e->direction = SMOOTH;
    bool aside = mods & 2 && !right;
    e->dx = aside ? down : right; e->dy = aside ? 0 : down; e->state = keys_down(mods) & ~(uint32_t)SHIFT;
    // For a browser the wheel is no click.
    if (!p->panel) touched(p);
    give(p, e);
}

static uint32_t name_of(uint32_t code) {
    static const uint32_t ARROWS_ON[] = { 0xff52, 0xff54, 0xff51, 0xff53 };
    if (code >= 0xf700 && code <= 0xf703) return ARROWS_ON[code - 0xf700];
    if (code >= 0xf704 && code <= 0xf70f) return 0xffbe + code - 0xf704;
    switch (code) {
        case 8: case 127: return 0xff08; case 9: return 0xff09; case 10: case 13: return 0xff0d; case 27: return 0xff1b;
        case 0xf727: return 0xff63; case 0xf728: return 0xffff; case 0xf729: return 0xff50; case 0xf72b: return 0xff57; case 0xf72c: return 0xff55; case 0xf72d: return 0xff56;
        default: return gdk_unicode_to_keyval(code);
    }
}

static void key(Page *p, int type, uint32_t name, uint32_t state, uint32_t time) {
    Key *e = event(p, type, true);
    e->time = time; e->keyval = name; e->state = state;
    KeymapKey *all = NULL; int count = 0;
    if (gdk_keymap_get_entries_for_keyval(gdk_keymap_get_for_display(gdk_display_get_default()), name, &all, &count) && count) {
        e->keycode = (uint16_t)all[0].keycode; e->group = (uint8_t)all[0].group;
    }
    g_free(all);
    give(p, e);
}

// `ui` does not tell when a key comes up, so each one does so at once.
void wf_type(Page *p, uint32_t code, uint32_t letter, uint32_t mods, double own) {
    if (!gtk_widget_get_window(p->view)) return;
    uint32_t name = letter ? gdk_unicode_to_keyval(letter) : name_of(code), state = keys_down(mods);
    begins(p);
    // Shift and Tab have a name of their own together.
    if (name == 0xff09 && state & SHIFT) name = 0xfe20;
    // No two keys have the same time, so one that the page leaves is known by it.
    static uint32_t last;
    uint32_t time = (uint32_t)wf_now();
    last = time > last ? time : last + 1;
    if (p->panel && code) { unsigned at = p->panel->keys++ % 64; p->panel->given[at].time = last; p->panel->given[at].a = code; p->panel->given[at].b = own; p->panel->given[at].c = mods; }
    key(p, EV_KEY_DOWN, name, state, last);
    if (wf_lives(p)) key(p, EV_KEY_UP, name, state, last);
}

static uint32_t agent_time(uint32_t least) {
    static uint32_t last;
    uint32_t now = (uint32_t)wf_now();
    return last = now > last + least ? now : last + least;
}
void wf_agent_touches(Page *p) { begins(p); by_agent = true; }
void wf_agent_mouse(Page *p, int kind, double x, double y, uint32_t button, int clicks) {
    // WebKit counts two clicks as a double one when they come within this time.
    enum { APART = 1000 };
    if (kind != MOVE) p->panel->dragging = kind == PRESS;
    if (!gtk_widget_get_window(p->view)) return;
    double own = gtk_widget_get_scale_factor(p->view);
    uint32_t bit = (uint32_t)BUTTON_1 << (button - 1);
    x *= p->scale / own; y *= p->scale / own;
    if (kind == MOVE) {
        Motion *e = event(p, EV_MOTION, false);
        e->time = agent_time(1); e->x = x; e->y = y; e->x_root = x; e->y_root = y; e->state = clicks ? 0 : bit;
        give(p, e);
        return;
    }
    Button *e = event(p, kind == PRESS ? EV_PRESS : EV_RELEASE, false);
    e->time = agent_time(kind == PRESS && clicks == 1 ? APART : 1); e->x = x; e->y = y; e->x_root = x; e->y_root = y; e->button = button; e->state = kind == PRESS ? 0 : bit;
    give(p, e);
}
void wf_agent_key(Page *p, uint32_t name, uint32_t state) {
    if (!gtk_widget_get_window(p->view)) return;
    uint32_t time = p->panel->agent_key = agent_time(1);
    key(p, EV_KEY_DOWN, name, state, time);
    if (wf_lives(p)) key(p, EV_KEY_UP, name, state, time);
}

static void focus(Object *widget, bool in) {
    Focus *e = gdk_event_new(EV_FOCUS);
    e->window = g_object_ref(gtk_widget_get_window(widget)); e->sent = 1; e->in = in;
    gtk_widget_event(widget, e);
    gdk_event_free(e);
}

void wf_keys(Page *p, bool on) {
    p->wants_keys = on;
    if (!gtk_widget_get_window(p->view) || p->keys == on) return;
    p->keys = on;
    if (on) gtk_widget_grab_focus(p->view);
    focus(p->window, on);
}

// Tab past the last field gives the focus to one of these, which stand before and after the page.
static int past_the_end(Object *edge, void *event, Page *p) {
    (void)edge; (void)event;
    if (!p->keys) return 0;
    wf_keys(p, false);
    wf_say(p, LEAVES, 0, 0, 0, 0, NULL);
    return 0;
}

void wf_hold_view(Page *p) {
    Object *box = gtk_box_new(1, 0), *before = gtk_drawing_area_new(), *after = gtk_drawing_area_new();
    Object *all[] = { before, p->view, after };
    for (int i = 0; i < 3; i++) gtk_box_pack_start(box, all[i], i == 1, i == 1, 0);
    for (int i = 0; i < 3; i += 2) { gtk_widget_set_can_focus(all[i], 1); ON(all[i], "focus-in-event", past_the_end, p); }
    gtk_container_add(p->window, box);
}

void wf_paste(Page *p, const char *text) { touched(p); webkit_web_view_execute_editing_command_with_argument(p->view, "InsertText", text); }

typedef int Keeps(Object *board, const void *kinds, unsigned count, void *give, void *clear, void *data, int owned);
static Keeps *keeps;

typedef void Clears(Object *board, void *data);
static Clears *clears;
static bool wayland;

static void has_copied(Object *board, const char *text, void *data) { (void)board; (void)data; if (text) wf_copied(text, !wayland); }

// Another program has copied something, or a page here has.
static void is_cleared(Object *board, void *data) {
    wf_copied(NULL, true);
    if (clears) clears(board, data);
}

// For WebKit a question of ours is a click, also for a time after it. So a page may copy only soon after a person touched one.
static int refuses(Object *board, const void *kinds, unsigned count, void *give, void *clear, void *data, int owned) { (void)board; (void)kinds; (void)count; (void)give; (void)clear; (void)data; (void)owned; return 0; }
static bool nobody_touched(void) {
    enum { LONG_AGO = 5000 };
    for (Page *p = wf_pages(); p; p = p->next) if (p->touched && wf_now() - p->touched < LONG_AGO) return false;
    return true;
}

static int keeps_and_tells(Object *board, const void *kinds, unsigned count, void *give, void *clear, void *data, int owned) {
    if (nobody_touched()) return 0;
    // What is marked goes into a second clipboard, which the middle button pastes. That of the person stays.
    if (board != gtk_clipboard_get(NULL) && by_agent) return 0;
    if (board != gtk_clipboard_get(NULL)) return keeps(board, kinds, count, give, clear, data, owned);
    // The clipboard calls the one before first.
    int good = keeps(board, kinds, count, give, is_cleared, data, owned);
    clears = (Clears *)clear;
    if (good) gtk_clipboard_request_text(board, has_copied, NULL);
    return good;
}

// Wayland takes a copy only from the program that has the keys, which is the app. And X11 forgets it when the helper ends. GTK has no signal for what its own program copies, so we stand in the class of its clipboard, where it puts a copy.
void wf_hear_copies(bool for_pictures) {
    enum { SET_CONTENTS = 136 };
    wayland = !strcmp(g_type_name_from_instance(gdk_display_get_default()), "GdkWaylandDisplay");
    uint8_t *type = *(uint8_t **)gtk_clipboard_get(NULL);
    Keeps *ours = for_pictures ? refuses : keeps_and_tells;
    memcpy(&keeps, type + SET_CONTENTS, sizeof keeps);
    memcpy(type + SET_CONTENTS, &ours, sizeof ours);
}
