// The mouse and the keys. The widgets are only pictures in the window of Blood, so it hears all, and gives them what is theirs.
#include "panel.h"
#include <commctrl.h>
#include <stdlib.h>

extern void blood_win_wake_ui(void);
void wf_window_ends(Window *w);

static bool in(Rect4 r, float x, float y) { return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h; }

static Slot *under(Window *w, POINT p) {
    float dots = GetDpiForWindow(w->hwnd) / 96.0f, x = (float)p.x / dots, y = (float)p.y / dots;
    for (uint32_t i = 0; i < w->cover_count; i++) if (in(w->covers[i], x, y)) return NULL;
    for (Slot *s = wf_slots(); s; s = s->next) if (s->in == w && s->composition && !s->dead && !s->veiled && in(s->part, x, y)) return s;
    return NULL;
}

static void give(Slot *s, UINT what, WPARAM wp, uint32_t data, POINT p) {
    enum { BUTTONS_AND_KEYS = 0x7f };
    // Its browser has ended.
    if (!s->composition) return;
    if (what == WM_MOUSELEAVE) p = (POINT){ 0, 0 }; else { p.x -= s->bounds.left; p.y -= s->bounds.top; }
    CALL(s->composition, COMPOSITION_MOUSE, (void *, UINT, UINT, UINT32, POINT), what, LOWORD(wp) & BUTTONS_AND_KEYS, data, p);
}

static void move_over(Window *w, Slot *s) {
    uint64_t life = s ? s->life : 0;
    if (life == w->over) return;
    Slot *before = wf_living(w->over);
    w->over = life;
    // The mouse of the agent stays, also in the middle of a drag.
    if (before && !wf_agent_acts(before) && !wf_point_mouse(before, WM_MOUSELEAVE, 0, 0, 0)) give(before, WM_MOUSELEAVE, 0, 0, (POINT){ 0, 0 });
    // For `ui` the pointer has left the window: nothing stays lit.
    if (s) DefSubclassProc(w->hwnd, WM_MOUSELEAVE, 0, 0);
}

void wf_left_unseen(Slot *s) { if (s->in->over != s->life) give(s, WM_MOUSELEAVE, 0, 0, (POINT){ 0, 0 }); }

// A button that was pressed before the person pointed belongs to the page.
static bool pointed(Window *w, Slot *s, UINT m, WPARAM wp, POINT p) {
    return s && s->scale && w->pressed != s->life && wf_point_mouse(s, m, wp, (float)((p.x - s->bounds.left) / s->scale), (float)((p.y - s->bounds.top) / s->scale));
}

static void take_keys(Window *w, Slot *s) {
    enum { BY_PROGRAM };
    if (!wf_answers(s)) return;
    w->keys = s->life;
    CALL_ENDS(s, s->controller, CONTROLLER_FOCUS, (void *, int), BY_PROGRAM);
}

// Blood's window class hears two clicks as two. A page wants to know that they are a double one.
static UINT doubled(UINT m, POINT p) {
    static ULONGLONG at; static POINT where; static UINT last;
    ULONGLONG now = GetTickCount64();
    bool twice = last == m && now - at <= GetDoubleClickTime() && abs(p.x - where.x) <= GetSystemMetrics(SM_CXDOUBLECLK) && abs(p.y - where.y) <= GetSystemMetrics(SM_CYDOUBLECLK);
    at = now; where = p; last = twice ? 0 : m;
    return twice ? m + (WM_LBUTTONDBLCLK - WM_LBUTTONDOWN) : m;
}

// True when it was for a widget.
static bool mouse(Window *w, UINT m, WPARAM wp, LPARAM lp) {
    POINT p = { (short)LOWORD(lp), (short)HIWORD(lp) };
    Slot *held = wf_living(w->pressed);
    bool ours = !held && GetCapture() == w->hwnd;
    switch (m) {
        case WM_MOUSEMOVE: {
            Slot *s = held ? held : ours ? NULL : under(w, p);
            if (!held) move_over(w, s);
            if (!s) return false;
            TRACKMOUSEEVENT t = { sizeof t, TME_LEAVE, w->hwnd, 0 };
            TrackMouseEvent(&t);
            if (pointed(w, s, m, wp, p)) return true;
            // Else the page would take it for the mouse of the agent, in the middle of a drag too.
            if (held || !wf_agent_acts(s)) give(s, m, wp, 0, p);
            return true;
        }
        case WM_LBUTTONDOWN: case WM_RBUTTONDOWN: case WM_MBUTTONDOWN: {
            Slot *s = held ? held : ours ? NULL : under(w, p);
            if (!s) { if (GetFocus() != w->hwnd) SetFocus(w->hwnd); w->keys = 0; return false; }
            move_over(w, s);
            if (pointed(w, s, m, wp, p)) return true;
            w->pressed = s->life;
            SetCapture(w->hwnd);
            take_keys(w, s);
            wf_used(s);
            wf_used_by_person(s);
            s->clicked = GetTickCount64();
            give(s, doubled(m, p), wp, 0, p);
            return true;
        }
        case WM_LBUTTONUP: case WM_RBUTTONUP: case WM_MBUTTONUP:
            if (!held) return !ours && pointed(w, under(w, p), m, wp, p);
            // Else one click could open two windows of a panel.
            if (!held->panel) held->clicked = GetTickCount64();
            if (!(wp & (MK_LBUTTON | MK_RBUTTON | MK_MBUTTON))) { w->pressed = 0; ReleaseCapture(); }
            give(held, m, wp, 0, p);
            return true;
        case WM_MOUSEWHEEL: {
            ScreenToClient(w->hwnd, &p);
            Slot *s = under(w, p);
            if (!s || !s->panel) return false;
            s->active = GetTickCount64();
            give(s, m, wp, (uint32_t)(int32_t)(short)HIWORD(wp), p);
            pointed(w, s, m, wp, p);
            return true;
        }
        // Up and down scrolls the page of Blood. Sideways goes to the widget if it is wider than its place.
        case WM_MOUSEHWHEEL: {
            ScreenToClient(w->hwnd, &p);
            Slot *s = under(w, p);
            if (!s || (!s->panel && s->wide * s->scale <= s->bounds.right - s->bounds.left + 1)) return false;
            wf_used(s);
            give(s, m, wp, (uint32_t)(int32_t)(short)HIWORD(wp), p);
            return true;
        }
        default: return false;
    }
}

// The key that ends the pointing, until it is up again, is nobody else's.
static bool escapes(Window *w, UINT m, WPARAM wp) {
    static bool taken;
    if (wp != VK_ESCAPE || (m != WM_KEYDOWN && m != WM_KEYUP && m != WM_CHAR)) return false;
    if (m == WM_KEYDOWN) { taken = wf_escape_pointing(w); return taken; }
    bool mine = taken;
    if (m == WM_KEYUP) taken = false;
    return mine;
}

LRESULT CALLBACK wf_hear(HWND hwnd, UINT m, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR data) {
    (void)id;
    Window *w = wf_window((uint64_t)data);
    if (!w) return DefSubclassProc(hwnd, m, wp, lp);
    if (escapes(w, m, wp)) return 0;
    switch (m) {
        case WM_MOUSELEAVE: move_over(w, NULL); break;
        case WM_CAPTURECHANGED: w->pressed = 0; break;
        case WM_SETCURSOR: {
            Slot *s = LOWORD(lp) == HTCLIENT ? wf_living(w->over) : NULL;
            HCURSOR c = s && wf_points(s) ? LoadCursorW(NULL, IDC_CROSS) : NULL;
            if (!c && s && s->composition) CALL(s->composition, COMPOSITION_CURSOR, (void *, HCURSOR *), &c);
            if (c) { SetCursor(c); return TRUE; }
            break;
        }
        case WM_TIMER:
            if (wp == AGAIN) { KillTimer(hwnd, AGAIN); blood_win_wake_ui(); return 0; }
            if (wp == WATCH) { wf_watch(w); return 0; }
            break;
        // Menus of a page open beside it.
        case WM_WINDOWPOSCHANGED:
            for (Slot *s = wf_slots(); s; s = s->next) if (s->in == w && s->controller && wf_answers(s)) CALL_ENDS(s, s->controller, CONTROLLER_MOVED, (void *));
            break;
        case WM_DESTROY: wf_window_ends(w); break;
        default: if (m >= WM_MOUSEFIRST && m <= WM_MOUSELAST && mouse(w, m, wp, lp)) return 0;
    }
    return DefSubclassProc(hwnd, m, wp, lp);
}

static void cursor_changed(Slot *s, void *sender, void *args, uint32_t data) {
    (void)args; (void)data;
    HCURSOR c = NULL;
    if (s->in->over != s->life || wf_points(s)) return;
    CALL(sender, COMPOSITION_CURSOR, (void *, HCURSOR *), &c);
    SetCursor(c);
}

static void got_keys(Slot *s, void *sender, void *args, uint32_t data) { (void)sender; (void)args; (void)data; s->in->keys = s->life; }

void wf_let_go(Slot *s) { if (s->in->keys == s->life) { s->in->keys = 0; SetFocus(s->in->hwnd); } }

// Tab past the last field.
static void focus_leaves(Slot *s, void *sender, void *args, uint32_t data) {
    (void)sender; (void)data;
    wf_let_go(s);
    CALL(args, FOCUS_HANDLED, (void *, BOOL), TRUE);
}

// Control with a letter, digit or sign belongs to the app. Undo, redo, cut, copy, paste and select all stay here.
bool wf_shortcut(Slot *s, UINT code, UINT scan, bool shift) {
    enum { UI_COMMAND = 1, UI_SHIFT = 2 };
    UINT c = MapVirtualKeyW(code, MAPVK_VK_TO_CHAR) & 0x7fff;
    if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    if (c <= ' ' || c > '~' || strchr("zxcvay", (int)c)) return false;
    wf_note(s, KEY, c, scan, UI_COMMAND | (shift ? UI_SHIFT : 0), 0, NULL);
    return true;
}

static void key_pressed(Slot *s, void *sender, void *args, uint32_t data) {
    (void)sender; (void)data;
    enum { DOWN = 0, UP };
    int kind = -1; UINT code = 0; INT more = 0;
    CALL(args, KEY_KIND, (void *, int *), &kind);
    CALL(args, KEY_CODE, (void *, UINT *), &code);
    CALL(args, KEY_LPARAM, (void *, INT *), &more);
    if (kind <= UP && escapes(s->in, kind == DOWN ? WM_KEYDOWN : WM_KEYUP, code)) { CALL(args, KEY_HANDLED, (void *, BOOL), TRUE); return; }
    if (kind != DOWN) return;
    wf_used(s);
    s->clicked = s->panel ? GetTickCount64() : s->clicked;
    // The page of a panel gets each key first, and tells which it left. One that hangs cannot.
    if (s->panel && !s->hung) return;
    if (code == VK_ESCAPE) { wf_let_go(s); CALL(args, KEY_HANDLED, (void *, BOOL), TRUE); return; }
    if (GetKeyState(VK_CONTROL) >= 0 || GetKeyState(VK_MENU) < 0) return;
    if (wf_shortcut(s, code, (more >> 16) & 0xff, GetKeyState(VK_SHIFT) < 0)) CALL(args, KEY_HANDLED, (void *, BOOL), TRUE);
}

void wf_hear_page(Slot *s) {
    wf_listen(s->controller, CONTROLLER_ON_KEY, s->life, key_pressed);
    wf_listen(s->controller, CONTROLLER_ON_FOCUS, s->life, got_keys);
    wf_listen(s->controller, CONTROLLER_ON_FOCUS_OUT, s->life, focus_leaves);
    wf_listen(s->composition, COMPOSITION_ON_CURSOR, s->life, cursor_changed);
}
