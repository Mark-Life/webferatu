// What an act opens beside the page: a menu, a color window, a list. Each is a window of the browser.
// The guard in the page stops most of them before they open. A page can hide one from it, in a closed part or by a method of a frame: that one is closed here.
#include "hands.h"
#include <wchar.h>

// `marks`: those that are there now are not of this act.
typedef struct { Slot *s; RECT beside; bool marks, found; } Look;

static RECT on_screen(const Slot *s) {
    RECT r = s->bounds;
    MapWindowPoints(s->in->hwnd, NULL, (POINT *)&r, 2);
    return r;
}

// The browser has a window for each page too, of the same kind, and as large as its panel.
static bool holds_a_page(const RECT *r) {
    for (Slot *s = wf_slots(); s; s = s->next) {
        RECT at = on_screen(s);
        if (labs(at.right - at.left - (r->right - r->left)) <= 2 && labs(at.bottom - at.top - (r->bottom - r->top)) <= 2) return true;
    }
    return false;
}

static BOOL CALLBACK look_at(HWND w, LPARAM with) {
    Look *l = (Look *)with;
    Hands *h = l->s->panel->hands;
    DWORD of = 0;
    RECT r, both;
    wchar_t kind[32] = L"";
    GetWindowThreadProcessId(w, &of);
    if (of != l->s->process || !IsWindowVisible(w) || (GetWindowLongW(w, GWL_EXSTYLE) & WS_EX_TRANSPARENT)) return TRUE;
    GetClassNameW(w, kind, 32);
    if (wcsncmp(kind, L"Chrome_WidgetWin_", 17) || !GetWindowRect(w, &r)) return TRUE;
    for (int i = 0; i < h->known_count; i++) if (h->known[i] == w) return TRUE;
    if (l->marks) { if (h->known_count < KNOWN) h->known[h->known_count++] = w; return TRUE; }
    if (holds_a_page(&r) || !IntersectRect(&both, &r, &l->beside)) return TRUE;
    l->found = true;
    PostMessageW(w, WM_CLOSE, 0, 0);
    return TRUE;
}

void wf_menus_before(Slot *s) {
    Look l = { .s = s, .marks = true };
    s->panel->hands->known_count = 0;
    EnumWindows(look_at, (LPARAM)&l);
}

bool wf_menus_closed(Slot *s) {
    enum { BESIDE = 8 };
    // The window for a new page has no size yet.
    for (Slot *o = wf_slots(); o; o = o->next) if (o->panel && !o->dead && !o->panel->open && o->panel->child) return false;
    Look l = { .s = s, .beside = on_screen(s) };
    InflateRect(&l.beside, BESIDE, BESIDE);
    EnumWindows(look_at, (LPARAM)&l);
    return l.found;
}
