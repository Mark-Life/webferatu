// The mouse and the keys. The widgets are only pictures in the page of Blood, so `ui` hears all. What is for a widget is taken out before `ui` reads it.
#include "app.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { UI_MOVE = 3, UI_DOWN, UI_UP, UI_SCROLL, UI_KEY, UI_TEXT, UI_BLUR = 12, UI_FOCUS };
enum { CONTROL_DOWN = 1, SHIFT_DOWN = 2, ALT_DOWN = 4 };

static bool in(Rect4 r, double x, double y) { return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h; }

static Slot *under(Window *w, double x, double y) {
    for (uint32_t i = 0; i < w->cover_count; i++) if (in(w->covers[i], (float)x, (float)y)) return NULL;
    for (Slot *s = wf_slots(); s; s = s->next) if (s->window == w->id && s->by && !s->fixed_scale && s->sized && !s->dead && !s->ended && !(s->tab && s->tab->veiled) && in(s->part, (float)x, (float)y)) return s;
    return NULL;
}

void wf_let_go(Window *w) {
    Slot *s = wf_living(w->keys);
    w->keys = 0;
    if (s) wf_tell(s, KEYS, 0, 0, 0, 0);
    w->tell_keys = true;
    blood_linux_wake_ui();
}

// The page had it first and did not take it. Escape gives the keys back, a shortcut is for the app.
void wf_key_left(Slot *s, Head h) {
    enum { ESCAPE = 27, MOST = sizeof((Window *)0)->left / sizeof(HostEvent) };
    Window *w = wf_window(s->window);
    if (!w) return;
    if ((int32_t)h.a == ESCAPE) { if (w->keys == s->life) wf_let_go(w); return; }
    if (w->left_count < MOST) w->left[w->left_count++] = (HostEvent){ .kind = UI_KEY, .mods = (uint32_t)h.c, .a = (int32_t)h.a, .b = (int32_t)h.b };
    blood_linux_wake_ui();
}

static void move_over(Window *w, Slot *s) {
    uint64_t life = s ? s->life : 0;
    if (life == w->over) return;
    Slot *before = wf_living(w->over);
    if (before) wf_tell(before, LEAVE, 0, 0, 0, 0);
    // For `ui` the pointer has left the window: nothing stays lit.
    if (s && !w->over) w->tell_left = true;
    if (!s) { w->tell_left = false; blood_ui_set_cursor(w->id, 0); }
    w->over = life;
    w->cursor = 0;
}

static void used(Slot *s) {
    if (s->touched) return;
    s->touched = true;
    wf_note(s, TOUCHED, 0, 0, 0, 0, NULL, 0);
}

typedef enum { THEIRS, OURS, GIVES_KEYS, TAKES_KEYS } Whose;

static Whose mouse(Window *w, const HostEvent *e) {
    // `ui` counts in its own points, 16 steps in each.
    double zoom = blood_ui_ui_scale(w->id), x = e->a / 16.0 * zoom, y = e->b / 16.0 * zoom;
    Slot *held = wf_living(w->pressed);
    // A button that goes down was up.
    uint32_t button = (uint32_t[]){ 1, 3, 2, 2 }[e->mods >> 16 & 3], keys = e->mods & 15;
    if (e->kind == UI_DOWN) w->buttons &= ~(1u << button);
    bool away = e->kind == UI_MOVE && e->a < 0 && e->b < 0;
    Slot *s = held ? held : away || w->buttons ? NULL : under(w, x, y);
    w->x = e->a; w->y = e->b;
    if (!held) move_over(w, s);
    if (!s) {
        if (e->kind == UI_DOWN) w->buttons |= 1u << button;
        if (e->kind == UI_UP) w->buttons = 0;
        return e->kind == UI_DOWN && w->keys ? TAKES_KEYS : THEIRS;
    }
    if (away) return OURS;
    double scale = s->scale ? s->scale : 1, left = (x - s->page.x) * scale, top = (y - s->page.y) * scale;
    if (e->kind == UI_MOVE) { wf_tell(s, MOVE, left, top, 0, keys); return OURS; }
    if (e->kind == UI_UP) {
        w->pressed = 0;
        wf_tell(s, RELEASE, left, top, button, keys);
        return OURS;
    }
    w->pressed = s->life;
    if (s->tab && s->tab->points) { wf_tell(s, PRESS, left, top, button, keys); return OURS; }
    bool had = w->keys == s->life;
    Slot *other = had ? NULL : wf_living(w->keys);
    if (other) wf_tell(other, KEYS, 0, 0, 0, 0);
    w->keys = s->life;
    if (!had) wf_tell(s, KEYS, 1, 0, 0, 0);
    used(s);
    wf_tell(s, PRESS, left, top, button, keys);
    return had ? OURS : GIVES_KEYS;
}

// Up and down scrolls the page of Blood. Sideways goes to the widget if it is wider than its place. A panel gets all.
static Whose wheel(Window *w, const HostEvent *e) {
    enum { A_NOTCH = 120 * 16 };
    Slot *s = wf_living(w->over);
    if (s && s->tab) { wf_tell(s, WHEEL, -(double)e->a / A_NOTCH, e->mods & 15, -(double)e->b / A_NOTCH, 0); return OURS; }
    double by = e->a ? e->a : e->mods & SHIFT_DOWN ? e->b : 0;
    if (!s || !by || s->wide * s->dots <= s->w + 1) return THEIRS;
    used(s);
    wf_tell(s, WHEEL, -by / A_NOTCH, e->mods & 15, 0, 0);
    return OURS;
}

static void paste(Window *w, Slot *s) {
    enum { MOST = 1 << 20 };
    uint8_t *text = malloc(MOST);
    uint64_t len = text ? blood_ui_clipboard_read(w->id, text, MOST) : 0;
    if (len && len <= MOST) { wf_send_text(s, (Head){ 0, PASTE, len, 0, 0, 0, 0 }, text); }
    free(text);
}

// Control with a letter, digit or sign belongs to the app. Undo, redo, cut, copy, paste and select all stay here.
static Whose key(Window *w, const HostEvent *e) {
    enum { ESCAPE = 27 };
    Slot *s = wf_living(w->keys);
    if (e->kind == UI_KEY && e->a == ESCAPE) for (Slot *o = wf_slots(); o; o = o->next) if (o->window == w->id && o->tab && o->tab->points) { wf_tell(o, TYPE, ESCAPE, 0, 0, 0); return OURS; }
    if (!s) return THEIRS;
    bool control = e->mods & CONTROL_DOWN && !(e->mods & ALT_DOWN);
    int32_t c = e->kind == UI_KEY ? e->a : e->b;
    // A panel gets each key, and says what its page left: see `wf_key_left`.
    if (s->tab && s->tab->hung && control && !strchr("zxcvay", c | 32)) return THEIRS;
    if (s->tab && !(control && (c | 32) == 'v' && getenv("WAYLAND_DISPLAY"))) { used(s); wf_tell(s, TYPE, e->kind == UI_KEY ? c : 0, e->kind == UI_TEXT ? c : 0, e->mods & 15, e->b); return OURS; }
    if (e->kind == UI_KEY && c == ESCAPE) { wf_tell(s, TYPE, ESCAPE, 0, 0, 0); wf_let_go(w); w->tell_keys = false; return TAKES_KEYS; }
    if (control && c > ' ' && c < 127 && !strchr("zxcvay", c | 32)) return THEIRS;
    used(s);
    if (control && (c | 32) == 'v' && getenv("WAYLAND_DISPLAY")) { paste(w, s); return OURS; }
    wf_tell(s, TYPE, e->kind == UI_KEY ? c : 0, e->kind == UI_TEXT ? c : 0, e->mods & 15, 0);
    return OURS;
}

static Whose whose(Window *w, const HostEvent *e) {
    switch (e->kind) {
        case UI_MOVE: case UI_DOWN: case UI_UP: return mouse(w, e);
        case UI_SCROLL: return wheel(w, e);
        case UI_KEY: case UI_TEXT: return key(w, e);
        // The window has the keys again, and so has the widget.
        case UI_FOCUS: { Slot *s = wf_living(w->keys); if (!s) return THEIRS; wf_tell(s, KEYS, 1, 0, 0, 0); return OURS; }
        case UI_BLUR: { Slot *s = wf_living(w->keys); if (!s) return THEIRS; wf_tell(s, KEYS, 0, 0, 0, 0); return OURS; }
        default: return THEIRS;
    }
}

// Called with what `ui` is about to read. Gives how many of these are left.
uint64_t webferatu_hear(uint64_t window, HostEvent *all, size_t room, uint64_t count) {
    enum { LEFT = -16 };
    wf_pump(window);
    Window *w = wf_window(window);
    uint64_t to = 0;
    for (uint64_t i = 0; i < count; i++) {
        HostEvent e = all[i];
        // Our own line has woken `ui`.
        if (!e.kind && wf_is_ours(e.a)) continue;
        if (!w) { all[to++] = e; continue; }
        Whose is = whose(w, &e);
        HostEvent said = { .mods = e.mods & 15, .t_ns = e.t_ns };
        if (is == GIVES_KEYS) { said.kind = UI_BLUR; all[to++] = said; continue; }
        if (is == OURS && w->tell_left) { w->tell_left = false; said.kind = UI_MOVE; said.a = said.b = LEFT; all[to++] = said; continue; }
        if (is == TAKES_KEYS && e.kind == UI_KEY) { said.kind = UI_FOCUS; all[to++] = said; continue; }
        // The click that takes the keys from a widget is for the app too.
        if (is == TAKES_KEYS) wf_let_go(w);
        // `ui` scrolls what is under the pointer, and believes that it has left. The move that came before the wheel has made room.
        if (e.kind == UI_SCROLL && is == THEIRS && w->over && to < i) {
            w->tell_left = true;
            said.kind = UI_MOVE; said.a = w->x; said.b = w->y;
            all[to++] = said;
        }
        if (is == THEIRS || is == TAKES_KEYS) all[to++] = e;
    }
    if (!w) return to;
    int told = 0;
    while (told < w->left_count && to < room) all[to++] = w->left[told++];
    w->left_count -= told;
    memmove(w->left, w->left + told, (size_t)w->left_count * sizeof *w->left);
    if (w->left_count) blood_linux_wake_ui();
    if (w->tell_keys && to < room) { w->tell_keys = false; all[to++] = (HostEvent){ .kind = UI_FOCUS }; }
    return to;
}
