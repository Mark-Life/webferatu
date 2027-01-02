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
void check_own_clipboard(void) {}
uint32_t check_copied(uint8_t *out, size_t len) { Slot *s = wf_slots(); return s ? (uint32_t)blood_ui_clipboard_read(s->window, out, len) : 0; }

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
