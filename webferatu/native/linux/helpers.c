// The processes with the pages, and the line to each.
#define _GNU_SOURCE
#include "app.h"
#include <poll.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/timerfd.h>
#include <time.h>
#include <unistd.h>

static Helper *helpers;
static void rewatch(Helper *h);

// `ui` knows the window of a picture only without this bit: see `hidden` in picture.blood.
static uint64_t host(const Helper *h) { enum { UNSEEN = 63 }; return h->kind == FOR_PICTURES ? h->id ^ 1ull << UNSEEN : h->id; }

static Helper *find(uint64_t id, int kind, bool dark) {
    Helper *h = helpers;
    while (h && (h->kind != kind || (kind != FOR_PANELS && h->id != id) || h->dark != dark || h->rests)) h = h->next;
    return h;
}
Helper *wf_helper_now(uint64_t window, int kind) { return find(window, kind, false); }

Helper *wf_helper(uint64_t window, int kind, bool dark) {
    Helper *h = find(window, kind, kind == FOR_PICTURES && dark);
    if (h && !h->watch && window) { h->id = window; rewatch(h); }
    if (h || (!window && kind == FOR_WIDGETS)) return h;
    int ends[2];
    h = calloc(1, sizeof *h);
    if (!h || socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, ends)) { free(h); return NULL; }
    h->pid = wf_start_helper(ends[1], kind);
    close(ends[1]);
    if (h->pid <= 0) { close(ends[0]); free(h); return NULL; }
    h->id = window; h->kind = kind; h->dark = kind == FOR_PICTURES && dark;
    h->wire = (Wire){ .fd = ends[0] };
    h->timer = timerfd_create(CLOCK_MONOTONIC, TFD_CLOEXEC | TFD_NONBLOCK);
    rewatch(h);
    h->next = helpers; helpers = h;
    return h;
}

static void unwatch(Helper *h) {
    if (h->watch) blood_ui_unwatch_fd(h->watch);
    if (h->timer_watch) blood_ui_unwatch_fd(h->timer_watch);
    h->watch = h->timer_watch = 0;
}
static void rewatch(Helper *h) {
    unwatch(h);
    h->watch = blood_ui_watch_fd(host(h), h->wire.fd, 0);
    h->timer_watch = blood_ui_watch_fd(host(h), h->timer, 0);
}

void wf_send_text(Slot *s, Head h, const void *text) {
    if (!s || !s->by) return;
    h.n = s->name;
    wf_send(&s->by->wire, h, text, -1);
    wf_flush(&s->by->wire);
}

void wf_tell(Slot *s, uint32_t kind, double a, double b, double c, double d) { wf_send_text(s, (Head){ 0, kind, 0, a, b, c, d }, NULL); }

static void copied(Helper *by, Head h, const char *text) {
    free(by->copied);
    by->copied = NULL;
    if (h.a && h.len) by->copied = strndup(text, h.len);
    else if (h.len) blood_ui_clipboard_write(by->id, (const uint8_t *)text, h.len);
}

// A copy can be on its way while the last widget closes.
static void last_copy(Helper *by) {
    enum { ENOUGH = 8 << 20 };
    wf_receive(&by->wire, ENOUGH);
    size_t at = 0; Head h; const char *text;
    while (wf_first(&by->wire, &h, &text, &at)) if (h.kind == COPIED) copied(by, h, text);
    for (int fd; (fd = wf_take_fd(&by->wire)) >= 0;) close(fd);
}

static void ends(Helper *h) {
    for (Helper **at = &helpers; *at; at = &(*at)->next) if (*at == h) { *at = h->next; break; }
    unwatch(h);
    static const char WHAT[] = "error:webferatu: the process with the pages has ended";
    last_copy(h);
    if (h->copied) blood_ui_clipboard_write(h->id, (const uint8_t *)h->copied, strlen(h->copied));
    free(h->copied);
    close(h->timer);
    close(h->wire.fd);
    wf_helper_ends(h->pid, h->kind == FOR_PANELS);
    for (Slot *s = wf_slots(); s; s = s->next) {
        if (s->by != h) continue;
        if (s->tab) { s->by = NULL; wf_tab_lost(s, h->rests); continue; }
        if (!s->dead) wf_note_line(s, WHAT, sizeof WHAT - 1);
        wf_stop_slot(s, CRASHED);
        s->by = NULL;
    }
    free(h->wire.in); free(h->wire.out); free(h->wire.gifts);
    free(h);
}

// The one with the panels decides itself when it ends, as sign-ins may live as long as the app.
void wf_helper_rests(Helper *h) {
    if (!h) return;
    Slot *other = NULL;
    for (Slot *s = wf_slots(); s; s = s->next) { if (s->by != h) continue; if (s->window == h->id || h->kind != FOR_PANELS) return; other = s; }
    if (h->kind != FOR_PANELS) ends(h);
    else if (other) { h->id = other->window; rewatch(h); }
    // That window may be gone soon. The next panel says which one wakes up.
    else unwatch(h);
}

static uint64_t now_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (uint64_t)t.tv_sec * 1000 + (uint64_t)t.tv_nsec / 1000000; }

// A helper that says nothing is asked now and then, and one that does not answer is ended: nobody else would ever tell.
static bool stands_still(Helper *h, bool spoke) {
    enum { ASK_AFTER = 5000, PATIENCE = 20000 };
    uint64_t now = now_ms();
    // That is for a person who looks into it with a debugger.
    if (getenv("WEBFERATU_LOUD")) return false;
    if (spoke || !h->heard) { h->heard = now; h->asked = 0; return false; }
    if (!h->asked && now - h->heard > ASK_AFTER) { h->asked = now; wf_send(&h->wire, (Head){ .kind = PING }, NULL, -1); wf_flush(&h->wire); }
    if (!h->asked || now - h->asked < PATIENCE) return false;
    static const char WHAT[] = "error:webferatu: the process with the pages stood still and was ended";
    for (Slot *s = wf_slots(); s; s = s->next) if (s->by == h && !s->dead) { wf_note_line(s, WHAT, sizeof WHAT - 1); if (!s->tab) wf_stop_slot(s, CRASHED); }
    kill(-h->pid, SIGKILL);
    return true;
}

// An app where nothing happens looks again only when it is called.
static void look_again(Helper *h) {
    enum { SECONDS = 3 };
    struct itimerspec set;
    if ((!h->asked && h->kind != FOR_PICTURES) || timerfd_gettime(h->timer, &set) || set.it_value.tv_sec || set.it_value.tv_nsec) return;
    timerfd_settime(h->timer, 0, &(struct itimerspec){ .it_value = { SECONDS, 0 } }, NULL);
}

static void pump(Helper *by) {
    enum { AT_ONCE = 8 << 20 };
    uint64_t rang;
    if (by->timer >= 0 && read(by->timer, &rang, sizeof rang) > 0) blood_ui_rearm_fd(by->timer_watch);
    wf_flush(&by->wire);
    size_t before = by->wire.in_len;
    wf_receive(&by->wire, AT_ONCE);
    if (!by->wire.over && stands_still(by, by->wire.in_len > before)) { ends(by); blood_linux_wake_ui(); return; }
    size_t at = 0; Head h; const char *text;
    while (wf_first(&by->wire, &h, &text, &at)) if (h.kind == COPIED) copied(by, h, text); else wf_hear(by, h, text);
    wf_done(&by->wire, at);
    if (by->wire.over) { ends(by); blood_linux_wake_ui(); return; }
    look_again(by);
    blood_ui_rearm_fd(by->watch);
}

void wf_pump(uint64_t window) {
    for (Helper *h = helpers, *next; h; h = next) { next = h->next; if (h->kind != FOR_WIDGETS || h->id == window) pump(h); }
}

bool wf_is_ours(int32_t fd) { for (Helper *h = helpers; h; h = h->next) if (fd == h->wire.fd || fd == h->timer) return true; return false; }
int wf_lines(struct pollfd *all, int room) {
    int n = 0;
    for (Helper *h = helpers; h && n < room; h = h->next) all[n++] = (struct pollfd){ h->wire.fd, (short)(POLLIN | (h->wire.out_len ? POLLOUT : 0)), 0 };
    return n;
}
