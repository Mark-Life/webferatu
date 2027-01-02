// Where the widgets stand: a second picture tree of the window of Blood, under that of `ui`.
#include "panel.h"
#include <commctrl.h>
#include <math.h>
#include <objbase.h>
#include <stdlib.h>

static const IID DESKTOP_DEVICE = { 0x5f4633fe, 0x1e08, 0x4cb8, { 0x8c, 0x75, 0xce, 0x24, 0x33, 0x3f, 0x56, 0x02 } };
STDAPI DCompositionCreateDevice2(void *graphics, REFIID iid, void **device);

extern void *blood_win_hwnd_for_host(uint64_t host);
extern void blood_win_wake_ui(void);

// The frame of a page before its first height.
enum { FIRST = 480 };

static Window *windows;
static Slot *slots;
static void *device;
// It has had a window of `ui`.
static bool in_app;

void *wf_device(void) { return device; }
Slot *wf_slots(void) { return slots; }
Window *wf_window(uint64_t id) { Window *w = windows; while (w && w->id != id) w = w->next; return w; }
Slot *wf_find(uint64_t window, uint32_t n) { Slot *s = slots; while (s && (s->window != window || s->n != n)) s = s->next; return s; }
Slot *wf_living(uint64_t life) { Slot *s = slots; while (s && s->life != life) s = s->next; return s; }

static void without_tree(Window *w) {
    for (Window **at = &windows; *at; at = &(*at)->next) if (*at == w) { *at = w->next; break; }
    RELEASE(w->root); RELEASE(w->target);
    CALL(device, DEVICE_COMMIT, (void *));
    free(w->covers);
    free(w);
}

static Window *with_tree(uint64_t id, HWND hwnd) {
    if (!device && FAILED(DCompositionCreateDevice2(NULL, &DESKTOP_DEVICE, &device))) return NULL;
    Window *w = calloc(1, sizeof *w);
    if (!w) return NULL;
    w->id = id; w->hwnd = hwnd;
    bool good = SUCCEEDED(CALL(device, DEVICE_TARGET, (void *, HWND, BOOL, void **), hwnd, FALSE, &w->target))
        && SUCCEEDED(CALL(device, DEVICE_VISUAL, (void *, void **), &w->root))
        && SUCCEEDED(CALL(w->target, TARGET_ROOT, (void *, void *), w->root));
    w->next = windows; windows = w;
    if (!good) { without_tree(w); return NULL; }
    return w;
}

// `ui` takes the upper of the two places that a window has for a picture tree. It is clear only if `ui` has one.
Window *wf_window_of(uint64_t id) {
    HWND hwnd = blood_win_hwnd_for_host(id);
    Window *w = wf_window(id);
    if (w || !hwnd || !(GetWindowLongPtrW(hwnd, GWL_EXSTYLE) & WS_EX_NOREDIRECTIONBITMAP)) return w;
    w = with_tree(id, hwnd);
    if (!w) return NULL;
    if (!SetWindowSubclass(hwnd, wf_hear, (UINT_PTR)wf_hear, (DWORD_PTR)id)) { without_tree(w); return NULL; }
    SetTimer(hwnd, WATCH, 5000, NULL);
    in_app = true;
    return w;
}

static HWND unseen(void) {
    // Chromium puts a clear window of its own where this one stands. It would take the clicks of the person there.
    enum { AWAY = -32000 };
    return CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"Static", L"", WS_POPUP, AWAY, AWAY, 640, 480, NULL, NULL, GetModuleHandleW(NULL), NULL);
}

HWND wf_keeper_parent(void) {
    static HWND hwnd;
    if (in_app && !hwnd) hwnd = unseen();
    return hwnd;
}

// For the pages that nobody sees: one window for all of an app, which is never opened. It stays, as a page can still be starting in it.
Window *wf_room_of(uint64_t id) {
    Window *w = wf_window(id);
    if (w) return w;
    // In a program without a window of `ui` nobody has done this. In others it changes nothing.
    (void)CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    HWND hwnd = unseen();
    return hwnd ? with_tree(id, hwnd) : NULL;
}

void wf_commit(Window *w) {
    if (!w || !w->changed) return;
    w->changed = false;
    CALL(device, DEVICE_COMMIT, (void *));
}

static void sides(void *clip, float left, float top, float right, float bottom) {
    const float all[] = { left, top, right, bottom };
    for (int i = 0; i < 4; i++) CALL(clip, CLIP_SIDES + 2 * i, (void *, float), all[i]);
}

static bool seen(Slot *s) { return s->part.w > 0 && s->part.h > 0; }

// `outer` cuts to what the scroll areas leave, `inner` stands in it and has the round corners. WebView2 draws in `inner`.
static bool stand_ready(Slot *s) {
    if (s->inner) return true;
    if (!s->composition || !s->in) return false;
    bool good = SUCCEEDED(CALL(device, DEVICE_VISUAL, (void *, void **), &s->outer)) && SUCCEEDED(CALL(device, DEVICE_VISUAL, (void *, void **), &s->inner))
        && SUCCEEDED(CALL(device, DEVICE_CLIP, (void *, void **), &s->cut)) && SUCCEEDED(CALL(device, DEVICE_CLIP, (void *, void **), &s->round));
    if (!good) return false;
    CALL(s->outer, VISUAL_CLIP, (void *, void *), s->cut);
    CALL(s->inner, VISUAL_CLIP, (void *, void *), s->round);
    CALL(s->outer, VISUAL_ADD, (void *, void *, BOOL, void *), s->inner, TRUE, NULL);
    CALL(s->in->root, VISUAL_ADD, (void *, void *, BOOL, void *), s->outer, TRUE, NULL);
    CALL(s->composition, COMPOSITION_TARGET, (void *, void *), s->inner);
    return true;
}

static LONG px(float points, double scale) { return lround(points * scale); }

static void owe(Slot *s, int what) { s->owes = what; wf_look_again(); }

void wf_stand(Slot *s) {
    if (s->dead || !s->zoom || !stand_ready(s)) return;
    double dots = s->room > 0 ? s->room : GetDpiForWindow(s->in->hwnd) / 96.0, scale = dots * s->zoom;
    RECT to = { px(s->page.x, dots), px(s->page.y, dots), px(s->page.x + s->page.w, dots), 0 };
    to.bottom = to.top + (s->sized ? px(s->page.h, dots) : px(FIRST, scale));
    bool some = seen(s) && !s->veiled;
    sides(s->cut, some ? px(s->part.x, dots) : 0, some ? px(s->part.y, dots) : 0, some ? px(s->part.x + s->part.w, dots) : 0, some ? px(s->part.y + s->part.h, dots) : 0);
    sides(s->round, 0, 0, to.right - to.left, to.bottom - to.top);
    for (int i = 0; i < 8; i++) CALL(s->round, CLIP_CORNERS + 2 * i, (void *, float), (float)(s->radius * dots));
    CALL(s->inner, VISUAL_X, (void *, float), (float)to.left);
    CALL(s->inner, VISUAL_Y, (void *, float), (float)to.top);
    wf_stand_mark(s);
    // A hidden page does not measure itself. One near the screen stays awake, so it has its picture when it comes in.
    RECT all;
    GetClientRect(s->in->hwnd, &all);
    bool awake = !s->sized || some || s->shots || (!s->veiled && to.bottom > -all.bottom && to.top < 2 * all.bottom);
    s->in->changed = true;
    bool sized = scale != s->scale, moved = !EqualRect(&to, &s->bounds), turned = awake != s->seen;
    if (!sized && !moved && !turned) return;
    if (!wf_answers(s)) { owe(s, STAND); return; }
    s->scale = scale; s->bounds = to; s->seen = awake;
    if (sized) CALL_ENDS(s, s->controller, CONTROLLER_SCALE, (void *, double), scale);
    if (moved) CALL_ENDS(s, s->controller, CONTROLLER_BOUNDS, (void *, RECT), to);
    if (turned) CALL_ENDS(s, s->controller, CONTROLLER_VISIBLE, (void *, BOOL), awake);
}

static void hide(Slot *s) {
    bool turned = s->seen && s->sized && s->controller && !s->shots;
    if (turned && !wf_answers(s)) owe(s, HIDE);
    else if (turned) { s->seen = false; CALL_ENDS(s, s->controller, CONTROLLER_VISIBLE, (void *, BOOL), FALSE); }
    s->part = (Rect4){ 0 };
    if (s->cut) { sides(s->cut, 0, 0, 0, 0); s->in->changed = true; }
}

void wf_stand_again(Slot *s) {
    int what = s->owes;
    s->owes = ALL_TOLD;
    if (what == HIDE && !seen(s)) hide(s); else wf_stand(s);
    wf_commit(s->in);
}

Slot *wf_new_slot(Window *w, uint32_t n, int kind) {
    static uint64_t lives;
    Slot *s = calloc(1, sizeof *s);
    struct Panel *p = s && kind == PANELS ? wf_new_panel() : NULL;
    if (!s || (kind == PANELS && !p)) { free(s); return NULL; }
    s->life = ++lives; s->window = w->id; s->n = n; s->in = w; s->kind = kind; s->panel = p;
    // A panel is as high as its place, and nothing is seen of it before its page.
    s->sized = s->veiled = p != NULL;
    s->active = GetTickCount64();
    Slot **at = &slots;
    while (*at) at = &(*at)->next;
    *at = s;
    return s;
}

uint32_t webferatu_open(uint64_t window, uint32_t n, const uint8_t *page, size_t len, uint32_t network, uint32_t localhost, uint32_t dark, float room, float scale) {
    Window *w = !wf_runtime() ? NULL : room > 0 ? wf_room_of(window) : wf_window_of(window);
    char *html = w ? malloc(len + 1) : NULL;
    Slot *s = html ? wf_new_slot(w, n, !network ? NOTHING : localhost ? ALL_OF_IT : NOT_LOCAL) : NULL;
    if (!s) { free(html); return 0; }
    s->html = html;
    memcpy(s->html, page, len);
    s->html_len = len;
    s->dark = dark;
    s->room = room > 0 ? scale : 0; s->follows = room > 0;
    wf_environment(s);
    return 1;
}

void wf_end_controller(Slot *s) {
    wf_forget_mark(s);
    if (s->outer) { CALL(s->in->root, VISUAL_REMOVE, (void *, void *), s->outer); s->in->changed = true; }
    wf_close_page(s);
    wf_commit(s->in);
    RELEASE(s->cut); RELEASE(s->round); RELEASE(s->inner); RELEASE(s->outer);
    s->bounds = (RECT){ 0 };
    s->scale = 0;
    s->seen = false;
    s->owes = ALL_TOLD;
}

// Before its page is closed nobody finds it any more: closing can call us.
static void remove_slot(Slot *s) {
    for (Slot **at = &slots; *at; at = &(*at)->next) if (*at == s) { *at = s->next; break; }
    Window *w = s->in;
    if (w && w->keys == s->life) { w->keys = 0; SetFocus(w->hwnd); }
    if (w && s->outer) { CALL(w->root, VISUAL_REMOVE, (void *, void *), s->outer); w->changed = true; }
    wf_ends_acting(s);
    wf_end_jobs(s);
    wf_forget_hands(s);
    wf_forget_mark(s);
    wf_end(s);
    wf_commit(w);
    RELEASE(s->cut); RELEASE(s->round); RELEASE(s->inner); RELEASE(s->outer);
    wf_free_panel(s->panel);
    while (s->waiting) { Script *x = s->waiting; s->waiting = x->next; free(x->text); free(x); }
    wf_forget_loads(s);
    free(s->html);
    free(s);
}

void webferatu_close(uint64_t window, uint32_t n) {
    wf_forget(window, n);
    Slot *s = wf_find(window, n);
    if (s) remove_slot(s);
}

// There is no last picture here, so its place is gray until its next page is there.
void webferatu_drop(uint64_t window, uint32_t n, const uint8_t *color, size_t len) {
    (void)color; (void)len;
    Slot *s = wf_find(window, n);
    if (!s) return;
    wf_note(s, DROPPED, 0, 0, 0, 0, NULL);
    remove_slot(s);
}

// The window ends: its pages go with it. Blood closes them later, and finds none.
void wf_window_ends(Window *w) {
    for (Slot *s = slots, *next; s; s = next) { next = s->next; if (s->in == w) { wf_forget(s->window, s->n); remove_slot(s); } }
    KillTimer(w->hwnd, WATCH);
    RemoveWindowSubclass(w->hwnd, wf_hear, (UINT_PTR)wf_hear);
    without_tree(w);
}

void webferatu_place(uint64_t window, uint32_t n, const Rect4 *page, const Rect4 *shown, float radius, float zoom, float view) {
    (void)view;
    Slot *s = wf_find(window, n);
    if (!s || (s->scale && !memcmp(&s->page, page, sizeof *page) && !memcmp(&s->part, shown, sizeof *shown) && s->radius == radius && s->zoom == zoom)) return;
    s->page = *page; s->part = *shown; s->radius = radius; s->zoom = zoom;
    wf_stand(s);
}

void webferatu_hide(uint64_t window, uint32_t n) { Slot *s = wf_find(window, n); if (s) { hide(s); wf_stop_pointing(s); } }

void webferatu_settle(uint64_t window, uint32_t nearest, float again) {
    (void)nearest;
    Window *w = wf_window(window);
    for (Slot *s = slots; s; s = s->next) if (s->panel && s->in == w) wf_panel_look(s);
    wf_commit(w);
    if (again > 0 && w) SetTimer(w->hwnd, AGAIN, (UINT)(again * 1000) + 1, NULL);
}

// Where menus and dialogs of `ui` lie above the widgets: the mouse is theirs there.
void webferatu_covers(uint64_t window, const Rect4 *rects, size_t count) {
    Window *w = wf_window(window);
    if (!w) return;
    Rect4 *all = count ? realloc(w->covers, count * sizeof *all) : w->covers;
    if (count && !all) return;
    w->covers = all; w->cover_count = (uint32_t)count;
    if (count) memcpy(all, rects, count * sizeof *all);
}

void wf_paint_ground(Slot *s) {
    if (!s->controller) return;
    uint32_t c = s->ground - 1;
    CALL(s->controller, CONTROLLER_BACKGROUND, (void *, Color), (s->ground ? (Color){ 255, (BYTE)(c >> 16), (BYTE)(c >> 8), (BYTE)c } : (Color){ 0 }));
}

// What `ui` has painted behind the widget, as 0xRRGGBB, or -1 when that is clear. The widget stands under that picture, so it cannot see it.
void webferatu_ground(uint64_t window, uint32_t n, int64_t color) {
    Slot *s = wf_find(window, n);
    if (!s || !s->controller || s->ground == (uint32_t)(color + 1)) return;
    s->ground = (uint32_t)(color + 1);
    wf_paint_ground(s);
}

void webferatu_unfocus(uint64_t window) {
    Window *w = wf_window(window);
    if (w && w->keys) { w->keys = 0; SetFocus(w->hwnd); }
}
