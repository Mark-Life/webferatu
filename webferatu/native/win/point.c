// The person points at something in a page. The mouse goes here and not to the page, which hears nothing of it.
#include "job.h"
#include "../eyes_js.h"
#include <stdio.h>
#include <stdlib.h>

static const double ANSWERS = 3, TURN = 0.01;

// It lives as long as its work. `over`: nobody points any more, and it only keeps the second click of a double click from the page, until `gone`.
typedef struct Pointer {
    float x, y, drawn_x, drawn_y;
    Rect4 drawn;
    bool moved, clicked, down, out, over;
    double gone;
} Pointer;

static double second_click(void) { return wf_now() + GetDoubleClickTime() / 1000.0; }

static void finish(Slot *s, Pointer *o, double gone) {
    o->over = true;
    o->gone = gone;
    wf_mark(s, NULL);
    if (!gone) s->panel->pointer = NULL;
}

void wf_stop_pointing(Slot *s) {
    Pointer *o = s->panel ? s->panel->pointer : NULL;
    if (!o || o->over) return;
    finish(s, o, o->clicked ? second_click() : 0);
    wf_note(s, PICKED, 0, 0, 0, 0, NULL);
}

bool wf_points(const Slot *s) { return s->panel && s->panel->pointer && !s->panel->pointer->over; }

bool wf_escape_pointing(Window *w) {
    bool some = false;
    for (Slot *s = wf_slots(); s; s = s->next) if (s->in == w && wf_points(s)) { wf_stop_pointing(s); some = true; }
    return some;
}

bool wf_point_mouse(Slot *s, UINT m, WPARAM wp, float x, float y) {
    Pointer *o = s->panel ? s->panel->pointer : NULL;
    if (!o) return false;
    if (o->over) {
        if (m == WM_LBUTTONDOWN) o->gone = second_click();
        return m != WM_MOUSEWHEEL && m != WM_MOUSEHWHEEL;
    }
    if (m == WM_MOUSELEAVE) { o->out = true; if (!o->clicked) wf_mark(s, NULL); return true; }
    // Windows says too that the mouse moved when only the picture under it has.
    bool stands = m == WM_MOUSEMOVE && x == o->x && y == o->y && !o->out;
    o->x = x; o->y = y; o->out = false;
    o->down = m == WM_LBUTTONDOWN || (o->down && (m != WM_MOUSEMOVE || wp & MK_LBUTTON));
    if (m == WM_LBUTTONUP) { o->clicked |= o->down; o->down = false; }
    o->moved |= !stands && m != WM_LBUTTONDOWN && m != WM_LBUTTONUP;
    return m != WM_MOUSEWHEEL && m != WM_MOUSEHWHEEL;
}

static bool holds(Rect4 a, Rect4 b) { return b.x >= a.x - 2 && b.y >= a.y - 2 && b.x + b.w <= a.x + a.w + 2 && b.y + b.h <= a.y + a.h + 2; }

static void draw(Slot *s, Pointer *o, const Rect4 *at, float x, float y) {
    o->drawn = at ? *at : (Rect4){ 0 };
    o->drawn_x = x; o->drawn_y = y;
    wf_mark(s, o->out ? NULL : at);
}

static void look(Job *j, Slot *s, Pointer *o) {
    Rect4 at;
    float x = o->x, y = o->y;
    o->moved = false;
    wchar_t *found = wf_at(j, s, x, y, false, &at, NULL, wf_now() + ANSWERS);
    if (wf_goes_on(j) && !o->over) draw(s, o, found ? &at : NULL, x, y);
    free(found);
}

static char *plain(wchar_t *t) {
    for (wchar_t *c = t; c && *c; c++) if (*c < ' ' || (*c >= 0x7f && *c < 0xa0)) *c = ' ';
    char *out = wf_narrow(t);
    free(t);
    return out;
}

// What the world of the page says of its own code. It can say anything, but only in this form.
typedef struct { char *part, *file; double line, column; } Source;
static Source source_of(Job *j, Slot *s, const Frame *f, const wchar_t *found, double until) {
    enum { LONGEST_NAME = 200, LONGEST_FILE = 2000 };
    wchar_t *path = wf_value(wf_member(found, L"path"));
    char *p = path ? wf_narrow(path) : NULL, *first = p ? wf_format("path=%s", p) : NULL;
    wchar_t *r = first ? wf_in_page(j, s, f, SOURCE_JS, first, until) : NULL;
    const wchar_t *one = wf_first(r), *two = wf_next(one), *line = wf_next(two), *column = wf_next(line);
    wchar_t *part = wf_string(one), *file = wf_string(two);
    bool good = part && file && column && !wf_next(column) && wcschr(L"-0123456789", *line) && wcschr(L"-0123456789", *column) && (*part || *file) && wcslen(part) <= LONGEST_NAME && wcslen(file) <= LONGEST_FILE;
    Source out = { good ? plain(part) : NULL, good ? plain(file) : NULL, good ? wf_number(line) : 0, good ? wf_number(column) : 0 };
    if (!good) { free(part); free(file); }
    free(r); free(first); free(p); free(path);
    return out;
}

static void tell(Slot *s, const wchar_t *found, Rect4 at, Source from, uint8_t *png, size_t len) {
    static const wchar_t *const ALL[] = { L"name", L"selector", L"text", L"html", L"address" };
    char *parts[5];
    for (int i = 0; i < 5; i++) { wchar_t *t = wf_string(wf_member(found, ALL[i])); parts[i] = plain(t ? t : wf_copy(L"")); }
    char *all = wf_format("%s\x1f%s\x1f%s\x1f%s\x1f%s\x1f%s\x1f%s\x1f%.0f\x1f%.0f", parts[0], parts[1], parts[2], parts[3], parts[4], from.part ? from.part : "", from.file ? from.file : "", from.line, from.column);
    wf_sight(s, PICKED, at.x, at.y, at.w, at.h, all ? all : "", png, len);
    for (int i = 0; i < 5; i++) free(parts[i]);
    free(all);
}

static void pick(Job *j, Slot *s, Pointer *o) {
    double until = wf_now() + ANSWERS;
    float x = o->x, y = o->y;
    Rect4 at;
    Frame in = { 0 };
    wchar_t *found = wf_at(j, s, x, y, true, &at, &in, until);
    if (wf_goes_on(j) && !o->over && !found && wf_now() >= until) wf_stop_pointing(s);
    // Nothing stands there, or the page has moved under a mouse that stood still, and the person has not seen yet what this is: they go on pointing.
    bool other = found && x == o->drawn_x && y == o->drawn_y && (!holds(o->drawn, at) || !holds(at, o->drawn));
    if (wf_goes_on(j) && !o->over) draw(s, o, found ? &at : NULL, x, y);
    if (found && !other && !o->over && wf_goes_on(j)) {
        size_t len = 0;
        Source from = source_of(j, s, &in, found, until);
        uint8_t *png = o->over ? NULL : wf_shoot(j, s, &at, &len, until);
        if (wf_goes_on(j) && !o->over) { finish(s, o, second_click()); tell(s, found, at, from, png, len); }
        free(from.part); free(from.file); free(png);
    }
    o->clicked = false;
    free(found); free(in.session); free(in.id);
}

static void point(Job *j, Slot *s, void *with) {
    Pointer *o = with;
    while (wf_goes_on(j) && !o->over) {
        if (o->clicked) pick(j, s, o);
        else if (o->moved) look(j, s, o);
        else wf_pause(j, TURN);
    }
    while (wf_goes_on(j) && s->panel->pointer == o && wf_now() < o->gone) wf_pause(j, TURN);
    if (s->panel->pointer == o) s->panel->pointer = NULL;
    if (wf_goes_on(j) && !s->panel->pointer) wf_left_unseen(s);
}

void webferatu_pick(uint64_t window, uint32_t n, uint32_t on) {
    Slot *s = wf_find(window, n);
    if (!s || !s->panel || (on && wf_points(s))) return;
    if (!on && wf_points(s)) { wf_stop_pointing(s); return; }
    Pointer *o = on && !s->veiled && s->part.w > 0 && s->part.h > 0 ? calloc(1, sizeof *o) : NULL;
    if (o) o->x = o->y = -1;
    s->panel->pointer = o;
    if (o && wf_job(s, point, o)) { if (s->in->over == s->life) SetCursor(LoadCursorW(NULL, IDC_CROSS)); return; }
    s->panel->pointer = NULL;
    wf_note(s, PICKED, 0, 0, 0, 0, NULL);
}
