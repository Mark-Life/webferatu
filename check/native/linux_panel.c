// Linux: the page of a panel, its process, its keys, and windows that nobody asked for.
#include "../../webferatu/native/linux/app.h"
#include "linux.h"
#include <signal.h>
#include <string.h>
#include <unistd.h>

void check_mouse(uint64_t h, float x, float y, uint32_t kind);
extern _Atomic uint32_t wf_site_said;

static Slot *panel(uint64_t h) { for (Slot *s = wf_slots(); s; s = s->next) if (s->window == h && s->tab) return s; return NULL; }

uint32_t check_hidden(uint64_t h) { Slot *s = panel(h); return !s || s->tab->veiled; }
uint32_t check_focus(uint64_t h) {
    Slot *s = panel(h);
    Window *w = wf_window(h);
    if (!s || !w) return 0;
    w->keys = s->life;
    wf_tell(s, KEYS, 1, 0, 0, 0);
    return 1;
}
// Without a window: the process that has all panels.
uint32_t check_process(uint64_t h) {
    Helper *all = wf_helper_now(0, FOR_PANELS);
    return !all ? 0 : h ? (uint32_t)linux_page(all->pid) : (uint32_t)all->pid;
}
uint32_t check_alive(uint32_t pid) { return linux_alive((pid_t)pid); }
void check_button(uint64_t h, float x, float y, uint32_t kind) { check_mouse(h, x, y, kind); }

// This X server has nobody else.
void check_own_clipboard(void) { blood_ui_clipboard_write(linux_app, (const uint8_t *)"nothing", 7); }
uint32_t check_copied(uint8_t *out, size_t len) { return (uint32_t)blood_ui_clipboard_read(linux_app, out, len); }

uint32_t check_catch_questions(void) { check_windows(); return 1; }
uint32_t check_questions(void) { return check_windows(); }
uint32_t check_catch_file_windows(void) { check_windows(); return 1; }
uint32_t check_file_windows(void) { return 0; }

// The page asks for both. 0: it waits, 2: it has them, 3: no.
uint32_t check_camera_said(void) { return wf_site_said; }
uint32_t check_camera(uint64_t h) {
    static const char ASK[] = "navigator.mediaDevices.getUserMedia({audio:true,video:true}).then(()=>2,e=>{console.warn('camera',e.name);return 3}).then(n=>fetch('/camera'+n))";
    Slot *s = panel(h);
    if (!s) return 9;
    wf_site_said = 0;
    wf_send_text(s, (Head){ 0, RUN, sizeof ASK - 1, 0, 0, 0, 0 }, ASK);
    for (int i = 0; i < 100 && !wf_site_said; i++) { wf_pump(h); usleep(10000); }
    return wf_site_said;
}

// The process that gets things from the web.
uint32_t check_kill_network(uint64_t h, bool newest) { Helper *all = wf_helper_now(h, FOR_PANELS); pid_t net = all ? linux_child(all->pid, "WebKitNetworkPr", newest) : 0; return net && !kill(net, SIGKILL); }

// 0: the process with all panels ends. 1: it stands still. 2 is for Windows, where a proxy belongs to the browser.
uint32_t check_panel_browser(uint64_t h, uint32_t what) { Helper *all = wf_helper_now(h, FOR_PANELS); return all && (what == 2 || !kill(all->pid, what ? SIGSTOP : SIGKILL)); }

// What stands above the page, as it is in the picture that the app got: a frame in this blue, and a pointer in another one.
enum { FRAME_BLUE = 0xffff840a, POINTER_BLUE = 0xffff6600 };
typedef struct { int x, y, r, d, count; } Seen;
static Seen seen_in(uint64_t h, uint32_t color) {
    Seen a = { 1 << 30, 1 << 30, -1, -1, 0 };
    Slot *s = panel(h);
    wf_pump(h);
    const uint32_t *all = s ? (const uint32_t *)(const void *)s->shared : NULL;
    for (int y = 0; all && y < s->drawn_h; y++) for (int x = 0; x < s->drawn_w; x++) if (all[y * s->drawn_w + x] == color) {
        a.count++;
        if (x < a.x) a.x = x;
        if (y < a.y) a.y = y;
        if (x > a.r) a.r = x;
        if (y > a.d) a.d = y;
    }
    return a;
}
uint32_t check_ghosts(uint64_t h) { return seen_in(h, POINTER_BLUE).count > 20; }
uint32_t check_pointers(uint64_t h) { Slot *s = panel(h); return s && s->tab->points; }
// Its line lies `out` outside of what it is for. At the edge of the panel that part is not in the picture.
static Seen framed(uint64_t h, int out) {
    Seen a = seen_in(h, FRAME_BLUE);
    if (!a.count) return a;
    Slot *s = panel(h);
    const uint32_t *all = (const uint32_t *)(const void *)s->shared;
    if (!a.x && all[(a.y + a.d) / 2 * s->drawn_w] != FRAME_BLUE) a.x = -out;
    if (!a.y && all[(a.x + a.r) / 2] != FRAME_BLUE) a.y = -out;
    return a;
}
float check_ghost_wide(uint64_t h) { Seen a = framed(h, 3); return (float)(a.r - a.x + 1 - 6); }
float check_outline(uint64_t h, uint32_t what) {
    Seen a = framed(h, 2);
    return a.count ? (float)(int[]){ a.x + 2, a.y + 2, a.r - a.x + 1 - 4, a.d - a.y + 1 - 4 }[what & 3] : -1;
}
void check_move(uint64_t h, float x, float y) { check_mouse(h, x, y, 1); }
void check_hand(uint64_t h, float x, float y) { check_mouse(h, x, y, 1); }
uint32_t check_page_keys(uint64_t h) { Slot *s = panel(h); Window *w = wf_window(h); return s && w && w->keys == s->life; }
// No menu and no window of the system can come: a list is a part of the page.
uint32_t check_catch_menus(void) { check_windows(); return 1; }
uint32_t check_menus(uint64_t h) { return check_windows(); }
void check_deaf(uint32_t on) { Helper *all = wf_helper_now(0, FOR_PANELS); pid_t page = all ? linux_page(all->pid) : 0; if (page) kill(page, on ? SIGSTOP : SIGCONT); }
