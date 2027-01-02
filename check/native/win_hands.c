// Windows: an agent in a panel. What it could open, and what the person sees of it.
#include "../../webferatu/native/win/hands.h"
#include <locale.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

uint32_t check_focused(uint64_t h);
void check_mouse(uint64_t h, float x, float y, uint32_t kind);
bool check_ours(DWORD program);

static Slot *panel(uint64_t h) { for (Slot *s = wf_slots(); s; s = s->next) if (s->window == h && s->panel) return s; return NULL; }

uint32_t check_comma(uint32_t on) { setlocale(LC_ALL, on ? "de-DE" : "C"); char b[8]; snprintf(b, sizeof b, "%.1f", 0.5); return b[1] == ','; }
uint32_t check_ghosts(uint64_t h) { Slot *s = panel(h); return s && s->panel->ghost.shown; }
float check_ghost_wide(uint64_t h) { Slot *s = panel(h); return s ? roundf(s->panel->ghost.at.w * s->zoom) - 2 : 0; }
uint32_t check_page_keys(uint64_t h) { return check_focused(h); }

// Menus, lists and windows of a page are windows of the browser. One thread sees each that comes, and closes it after a moment.
enum { MOST = 400 };
static struct { HWND w; ULONGLONG at; } all[MOST];
static int count;
static volatile LONG opened;
static BOOL CALLBACK see_one(HWND w, LPARAM with) {
    wchar_t kind[64] = L"", file[MAX_PATH] = L"";
    DWORD of = 0, size = MAX_PATH;
    if (!IsWindowVisible(w)) return TRUE;
    for (int i = 0; i < count; i++) {
        if (all[i].w != w) continue;
        if (all[i].at && GetTickCount64() - all[i].at > 1000) { PostMessageW(w, WM_CANCELMODE, 0, 0); PostMessageW(w, WM_CLOSE, 0, 0); }
        return TRUE;
    }
    GetClassNameW(w, kind, 64);
    GetWindowThreadProcessId(w, &of);
    HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, of);
    if (p) { QueryFullProcessImageNameW(p, 0, file, &size); CloseHandle(p); }
    bool menu = !with && check_ours(of) && (!wcscmp(kind, L"#32768") || (wcsstr(file, L"msedgewebview2") && wcscmp(kind, L"tooltips_class32") && wcscmp(kind, L"SysDragImage")));
    // What holds a page is there all the time: nothing is drawn in it.
    enum { HOLDS_A_PAGE = WS_EX_NOACTIVATE | WS_EX_LAYERED | WS_EX_NOREDIRECTIONBITMAP | WS_EX_TOOLWINDOW };
    LONG style = GetWindowLongW(w, GWL_STYLE), more = GetWindowLongW(w, GWL_EXSTYLE);
    RECT r = { 0 };
    // It ended meanwhile, or has no size yet.
    if (!GetWindowRect(w, &r) || IsRectEmpty(&r)) return TRUE;
    if (menu) { printf("       a window of the browser: %ls %lx %lx, %ld %ld %ld %ld\n", kind, style, more, r.left, r.top, r.right, r.bottom); printf("       holds a page: %d\n", FindWindowExW(w, NULL, L"Chrome_RenderWidgetHostHWND", NULL) != NULL); fflush(stdout); }
    menu = menu && ((more & HOLDS_A_PAGE) != HOLDS_A_PAGE || r.bottom - r.top < 300);
    if (count < MOST) { all[count].w = w; all[count++].at = menu ? GetTickCount64() : 0; }
    if (menu) InterlockedIncrement(&opened);
    return TRUE;
}
static void tell_gone(void) {
    for (int i = 0; i < count; i++) {
        if (!all[i].at || (IsWindow(all[i].w) && IsWindowVisible(all[i].w))) continue;
        printf("       it is gone after %llu ms\n", GetTickCount64() - all[i].at);
        fflush(stdout);
        all[i] = all[--count]; i--;
    }
}
static DWORD WINAPI see_all(void *none) { (void)none; for (;;) { EnumWindows(see_one, 0); tell_gone(); Sleep(30); } }
uint32_t check_catch_menus(void) {
    static HANDLE seer;
    if (!seer) { EnumWindows(see_one, 1); seer = CreateThread(NULL, 0, see_all, NULL, 0, NULL); }
    return seer != NULL;
}
uint32_t check_menus(uint64_t h) { (void)h; return (uint32_t)opened; }

// In place of a drag of Windows, which would hold the mouse. Each panel tells.
static uint32_t dragged;
static uint64_t told[64];
static int told_count;
static const IID COMPOSITION_5 = { 0x8d0f82eb, 0x7c33, 0x5a4c, { 0x91, 0x08, 0x84, 0xca, 0x28, 0xcc, 0xc3, 0xb4 } };
static void drag_starts(Slot *s, void *sender, void *args, uint32_t data) {
    enum { HANDLED = 6 };
    (void)s; (void)sender; (void)data;
    dragged++;
    CALL(args, HANDLED, (void *, BOOL), TRUE);
}
uint32_t check_drags(void) {
    enum { ON_DRAG = 20 };
    for (Slot *s = wf_slots(); s; s = s->next) {
        bool known = !s->panel || !s->composition || told_count == 64;
        for (int i = 0; i < told_count && !known; i++) known = told[i] == s->life;
        void *wide = NULL;
        if (known) continue;
        told[told_count++] = s->life;
        if (SUCCEEDED(QUERY(s->composition, &COMPOSITION_5, &wide))) wf_listen(wide, ON_DRAG, s->life, drag_starts);
        else printf("       this WebView2 does not tell of a drag\n");
        RELEASE(wide);
    }
    return dragged;
}
uint32_t check_drag_ways(uint64_t h) { Slot *s = panel(h); return s && s->panel->hands && s->panel->hands->catches ? 0 : 3; }

// A key, the right button, the button in the middle: of the person, in the page.
void check_press(uint64_t h, uint32_t n, uint32_t kind) {
    (void)n;
    Slot *s = panel(h);
    if (!s) return;
    check_mouse(h, s->page.x + 300, s->page.y + 20, 1);
    DWORD down = kind == 1 ? MOUSEEVENTF_RIGHTDOWN : MOUSEEVENTF_MIDDLEDOWN, up = kind == 1 ? MOUSEEVENTF_RIGHTUP : MOUSEEVENTF_MIDDLEUP;
    INPUT all[2] = { { .type = INPUT_MOUSE, .mi.dwFlags = down }, { .type = INPUT_MOUSE, .mi.dwFlags = up } };
    SendInput(2, all, sizeof *all);
}

// From now on our scripts for the page get no answer, but the question if it is alive does: that one goes another way.
typedef HRESULT (STDMETHODCALLTYPE *InSession)(void *, const wchar_t *, const wchar_t *, const wchar_t *, void *);
static InSession real;
static HRESULT STDMETHODCALLTYPE no_answer(void *view, const wchar_t *session, const wchar_t *name, const wchar_t *with, void *then) { return wcscmp(name, L"Runtime.evaluate") || wcsstr(with, L"\"expression\":\"1\"") ? real(view, session, name, with, then) : S_OK; }
void check_deaf(uint32_t on) {
    static void **place;
    DWORD was;
    for (Slot *s = wf_slots(); s && !place; s = s->next) if (s->panel && s->view) place = &(*(void ***)s->view)[VIEW_TOOLS_IN];
    if (!place || !VirtualProtect(place, sizeof *place, PAGE_READWRITE, &was)) return;
    if (!real) real = (InSession)*place;
    *place = on ? (void *)no_answer : (void *)real;
    VirtualProtect(place, sizeof *place, was, &was);
}

uint32_t check_collect(uint64_t h) {
    Slot *s = panel(h);
    if (s) wf_tool(s, L"", L"HeapProfiler.collectGarbage", L"{}", NULL, 0);
    return s != NULL;
}
