#define _GNU_SOURCE
#include "panel.h"
#include <dirent.h>
#include <fcntl.h>
#include <math.h>
#include <signal.h>
#include <stdio.h>
#include <locale.h>
#include <stdlib.h>
#include <string.h>
#include <sys/prctl.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

enum { G_IN = 1, G_OUT = 4, G_ERR = 8, G_HUP = 16 };
// What waits for an app that does not read: more than this, and only what it must know still goes.
enum { HEAVIEST = 16 << 20, AT_ONCE = 1 << 20, LONGEST = 1 << 20 };

Wire wf_wire = { .fd = SOCKET };
static Page *pages;
// Why there is no engine, or nothing.
static const char *missing;
static bool pushes, for_panels;
static mode_t old_umask;
int wf_old_umask(void) { return (int)old_umask; }

Page *wf_pages(void) { return pages; }

// The pages go with us, also one in an endless loop: all are in our group.
_Noreturn static void leave_now(void) { kill(0, SIGKILL); _exit(0); }

// The pages of panels too, but the process that writes what they stored ends by itself, when the line to us does.
static int is_over(void *data) { (void)data; _exit(0); }
static bool leaves;
static void leave(void) {
    // WebKit writes the values of a page half a second later.
    enum { LAST_WORDS = 800 };
    if (!for_panels || missing) leave_now();
    if (leaves) return;
    leaves = true;
    wf_hold_stores();
    for (Page *p = pages; p; p = p->next) if (p->view) { wf_end_files(p); webkit_web_view_terminate_web_process(p->view); }
    g_timeout_add(LAST_WORDS, is_over, NULL);
}

uint64_t wf_now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (uint64_t)t.tv_sec * 1000 + (uint64_t)t.tv_nsec / 1000000; }

static void say_saves(void);
static int push(int fd, int what, void *data) {
    (void)fd; (void)what; (void)data;
    wf_flush(&wf_wire);
    say_saves();
    bool all = !wf_wire.out_len;
    if (wf_wire.over) { leave(); return 0; }
    if (all) pushes = false;
    return !all;
}

static void send_it(Head h, const char *text, int fd) {
    wf_send(&wf_wire, h, text, fd);
    bool all = wf_flush(&wf_wire);
    if (wf_wire.over) { leave(); return; }
    if (!all && !pushes && !missing) { pushes = true; g_unix_fd_add(SOCKET, G_OUT, push, NULL); }
}

void wf_say_bytes(Page *p, uint32_t kind, double a, double b, double c, double d, const void *bytes, size_t len) { send_it((Head){ p->n, kind, len, a, b, c, d }, bytes, -1); }

// Of a page that nobody sees the app wants only its height, its end, and the first lines: it keeps 200 of each sort.
static bool of_use(Page *p, uint32_t kind, const char *text) {
    enum { LINES = 300, TALK = 0, ERRORS, OURS };
    if (p->over) return false;
    if (kind != LINE) return kind == HEIGHT || kind == STOPPED;
    static const char *const BEGINS[] = { "open:", "error:not loaded: ", "error:webferatu: " };
    int sort = strncmp(text, "error:", 6) ? TALK : ERRORS;
    for (int i = 0; i < 3; i++) if (!strncmp(text, BEGINS[i], strlen(BEGINS[i]))) sort = OURS;
    return p->lines[sort]++ < LINES;
}

static bool is_full(void) { return wf_wire.out_len - wf_wire.out_at > HEAVIEST; }

// What a page saved while the line was full. Only the newest counts, so a page that saves without end does not hold up the others.
static void say_save(Page *p) {
    char *text = p->save;
    bool lost = p->unsaved;
    p->save = NULL; p->unsaved = false;
    if (text) send_it((Head){ .n = p->n, .kind = SAVED, .len = strlen(text) }, text, -1);
    if (lost) send_it((Head){ .n = p->n, .kind = UNSAVED }, NULL, -1);
    free(text);
}
static void say_saves(void) { for (Page *p = pages; p && !is_full(); p = p->next) say_save(p); }

void wf_say(Page *p, uint32_t kind, double a, double b, double c, double d, const char *text) {
    if (!p || (p->for_picture && !of_use(p, kind, text))) return;
    // While pages talk without end, `push` has its turn too seldom to empty the line.
    if (is_full()) { wf_flush(&wf_wire); say_saves(); }
    bool talk = kind == LINE || kind == MESSAGE || kind == LINK;
    if (talk && is_full()) return;
    if (kind == SAVED) { free(p->save); p->save = NULL; p->unsaved = false; }
    if (kind == SAVED && is_full()) { p->save = strndup(text, LONGEST + 1); return; }
    if (kind == UNSAVED && is_full()) { p->unsaved = true; return; }
    if (kind == STOPPED || kind == DROPPED || kind == UNSAVED) say_save(p);
    // The app takes no longer one, and says so.
    size_t len = text ? strlen(text) : 0;
    if (len > LONGEST) len = LONGEST + 1;
    send_it((Head){ p->n, kind, len, a, b, c, d }, text, kind == BUFFER ? (int)a : -1);
}

void wf_copied(const char *text, bool keep) { send_it((Head){ 0, COPIED, text ? strlen(text) : 0, keep, 0, 0, 0 }, text, -1); }

void wf_line(Page *p, const char *level, const char *text) {
    size_t size = strlen(level) + strlen(text) + 2;
    char *all = malloc(size);
    if (!all) return;
    snprintf(all, size, "%s:%s", level, text);
    wf_say(p, LINE, 0, 0, 0, 0, all);
    free(all);
}

Page *wf_page(uint32_t n) { for (Page *p = pages; p; p = p->next) if (p->n == n) return p; return NULL; }
Page *wf_page_of(Object *view) { for (Page *p = pages; p; p = p->next) if (p->view == view) return p; return NULL; }
bool wf_lives(Page *p) { for (Page *q = pages; q; q = q->next) if (q == p) return !p->dead; return false; }

// In MB. `shared`: what WebKit has painted comes in such memory, and talk does not stay there.
typedef struct { size_t own, shared; } Used;
static Used megabytes(void) {
    unsigned long all = 0, mine = 0, shared = 0;
    FILE *f = fopen("/proc/self/statm", "re");
    if (f && fscanf(f, "%lu %lu %lu", &all, &mine, &shared) != 3) mine = shared = 0;
    if (f) fclose(f);
    size_t page = (size_t)sysconf(_SC_PAGESIZE);
    return (Used){ (mine - shared) * page >> 20, shared * page >> 20 };
}

// WebKit keeps what has come and is not read yet without a limit, and tells nobody how much that is, nor of which page.
// But a page with much in there is heard late, and was quick to say it. Only one with a good part of it can be the cause. So that one is ended, and one that is heard at once never, however much it says.
static void look_for_floods(void) {
    enum { TOO_MUCH = 1024, END = 3072, LATE = 500, MUCH = 256 << 20, STRANGE = 1 << 20, NEXT = 100, LONG = 3000, FAR = 256, SOME = 128 << 20 };
    static uint64_t halved, above, ended;
    uint64_t now = wf_now();
    Page *worst = NULL, *first = NULL;
    double most = 0, some = SOME;
    Used used = megabytes();
    size_t painted = 0;
    for (Page *p = pages; p; p = p->next) {
        // Two of ours: one is looked at, or packed.
        painted += (size_t)p->w * (size_t)p->h * 8 >> 20;
        if (p->dead) continue;
        // No page needs the way that our script takes, so much there is not good.
        // The pages are read one after the other. One that talked a moment ago and is not heard now has more there with each ms.
        double late = p->behind + (above && now - p->heard < LONG ? (double)(now - p->heard) : 0), lies = late * p->pace;
        double unread = late > LATE ? lies : 0, guilt = p->strays > STRANGE ? 1e18 + (double)p->strays : unread > MUCH ? unread : 0;
        if (guilt > most) { most = guilt; worst = p; }
        if (above && p->heard >= above && lies > some) { some = lies; first = p; }
    }
    if (used.own <= TOO_MUCH + painted) above = 0;
    else if (!above) above = now;
    // Many pages together can fill it, and none of them has so much there that it must be the cause. Then the one with the most goes.
    bool stays = above && (now - above > LONG || used.own > TOO_MUCH + FAR + painted);
    if (stays && !worst) worst = first;
    // After a page was ended, what it said is still read and thrown away. In that time others can fill it further, so the next one goes soon, when it has much there by then.
    if (above && now - ended > NEXT && worst) {
        above = ended = now;
        wf_stop_for(worst, CRASHED, "error:webferatu: the page was ended, as it talks faster than it can be read");
        webkit_web_view_terminate_web_process(worst->view);
    } else if (used.own + used.shared > END + 3 * painted) leave_now();
    if (now - halved < 1000) return;
    halved = now;
    for (Page *p = pages; p; p = p->next) p->strays /= 2;
}

static int look_again(void *data) { (void)data; look_for_floods(); return 1; }

bool wf_hears(Page *p, size_t said, double sent) {
    enum { LOOK_EACH = 8 << 20, OF_EACH = 500, WINDOW = 1000, SHORT = 100 };
    static size_t unseen;
    said += OF_EACH;
    struct timespec t;
    clock_gettime(CLOCK_REALTIME, &t);
    if (sent > 0) {
        p->heard = wf_now();
        p->behind = (double)t.tv_sec * 1000 + (double)t.tv_nsec / 1e6 - sent;
        if (!p->since || sent < p->since) { p->since = sent; p->talked = 0; }
        if (sent - p->since > WINDOW) { p->since += (sent - p->since) / 2; p->talked /= 2; }
        p->talked += said;
        p->pace = (double)p->talked / fmax(sent - p->since, SHORT);
    } else p->strays += said;
    if ((unseen += said) >= LOOK_EACH) { unseen = 0; look_for_floods(); }
    return !p->dead;
}

static void close_page(Page *p) {
    for (Page **at = &pages; *at; at = &(*at)->next) if (*at == p) { *at = p->next; break; }
    wf_end(p);
    while (p->waiting) { Script *x = p->waiting; p->waiting = x->next; free(x->text); free(x); }
    wf_forget_loads(p);
    free(p->html); free(p->save);
    free(p);
}

Page *wf_new_page(uint32_t n) {
    Page *p = calloc(1, sizeof *p);
    if (p) { p->n = n; p->scale = 1; p->next = pages; pages = p; }
    return p;
}

static bool no_engine(Page *p) {
    if (!missing) return false;
    char why[300];
    snprintf(why, sizeof why, "webferatu: no WebKitGTK 4.1 that works here: %s", missing);
    wf_line(p, "error", why);
    wf_say(p, STOPPED, NO_ENGINE, 0, 0, 0, NULL);
    close_page(p);
    return true;
}

static void open_page(Head h, const char *html) {
    Page *p = wf_page(h.n);
    if (p) close_page(p);
    if (!(p = wf_new_page(h.n))) return;
    int what = (int)h.a;
    p->online = what & NETWORK; p->local = what & LOCALHOST; p->dark = what & DARK; p->for_picture = what & FOR_PICTURE; p->html = strndup(html, h.len);
    if (!no_engine(p)) wf_open(p);
}

// Nothing that only this process knows is lost then.
static int rests(void *data) { (void)data; if (!leaves && !pages && !wf_keeps_signs()) { send_it((Head){ .kind = ENDS_ITSELF }, NULL, -1); leave(); } return 0; }

static void for_panel(Head h, const char *text) {
    enum { RESTS_AFTER = 10000 };
    Page *p = wf_page(h.n);
    char *own = malloc(h.len + 1);
    if (!own) return;
    memcpy(own, text, h.len); own[h.len] = 0;
    if (h.kind == FORGET) { if (!missing) { wf_forget_store(own); g_timeout_add(RESTS_AFTER, rests, NULL); } }
    else if (h.kind == BROWSE && !leaves) {
        const char *browser = own + strlen(own) + 1;
        if ((p = wf_new_page(h.n)) && !no_engine(p)) wf_browse(p, own, browser, browser + strlen(browser) + 1);
    } else if (p && p->panel && !p->dead) switch (h.kind) {
        case GO: wf_go(p, (int)h.a, own); break;
        case REPLY: wf_reply(p, (uint32_t)h.a, (int)h.b, own, h.len); break;
        case STOP_FILE: wf_stop_file(p, (uint32_t)h.a); break;
        case WAITS: wf_waits(p, (uint32_t)h.a, h.b); break;
        case SEE: wf_agent(p, "see", h.a, 0, 0); break;
        case PICK: wf_agent(p, "pick", h.a, 0, 0); break;
        case ACT: wf_agent_acts(p, own); break;
        case ALLOW: wf_agent(p, "allow", h.a, h.b, 0); break;
        case HANDS: wf_agent(p, "hands", h.a, 0, 0); break;
        default: break;
    }
    if (h.kind == CLOSE) { if (p) close_page(p); if (!missing) g_timeout_add(RESTS_AFTER, rests, NULL); }
    free(own);
}

static void hear(Head h, const char *text) {
    if (h.kind == OPEN) { open_page(h, text); return; }
    if (h.kind >= BROWSE || (h.kind == CLOSE && for_panels)) { for_panel(h, text); return; }
    Page *p = wf_page(h.n);
    if (!p) return;
    if (h.kind == END) wf_say(p, DROPPED, 1, 0, 0, 0, NULL);
    if (h.kind == CLOSE || h.kind == END) { close_page(p); return; }
    if (p->dead || (p->panel && wf_agent_hears(p, h))) return;
    switch (h.kind) {
        case STAND: if (h.d > 0) p->scale = h.d; wf_stand(p, (int)h.a, (int)h.b, h.c, h.d > 0); break;
        case MEASURED: p->measured = (uint32_t)h.a; break;
        case SHOOT: { char *own = strndup(text, h.len); if (own) wf_shoot(p, h.a, h.b, own); free(own); break; }
        case RUN: case TELL: case STYLE: {
            char *own = strndup(text, h.len);
            if (own) wf_script(p, (int)h.kind, (uint32_t)h.a, own);
            free(own);
            break;
        }
        case GROUND: p->ground = (Rgba){ h.a, h.b, h.c, h.d }; gtk_widget_queue_draw(p->view); break;
        case MOVE: case PRESS: case RELEASE: case LEAVE: wf_mouse(p, (int)h.kind, h.a, h.b, (uint32_t)h.c, (uint32_t)h.d); break;
        case WHEEL: wf_wheel(p, h.a, h.c, (uint32_t)h.b); break;
        case TYPE: wf_type(p, (uint32_t)h.a, (uint32_t)h.b, (uint32_t)h.c, h.d); break;
        case KEYS: wf_keys(p, h.a != 0); break;
        case PASTE: { char *own = strndup(text, h.len); if (own) wf_paste(p, own); free(own); break; }
        case TAKEN: p->taken_by_app = false; if (p->dirty.w > 0) gtk_widget_queue_draw(p->view); break;
        default: break;
    }
}

static bool listen_once(void) {
    wf_receive(&wf_wire, AT_ONCE);
    size_t at = 0; Head h; const char *text;
    bool some = wf_wire.in_len > 0;
    // What is asked can close a page or call us again, but never moves what was read.
    while (wf_first(&wf_wire, &h, &text, &at)) { hear(h, text); some = true; }
    wf_done(&wf_wire, at);
    // The app may have more that did not fit into the line.
    if (some) send_it((Head){ 0, GO_ON, 0, 0, 0, 0, 0 }, NULL, -1);
    return !wf_wire.over;
}

static int arrives(int fd, int what, void *data) {
    (void)fd; (void)what; (void)data;
    // The app has ended.
    if (listen_once()) return 1;
    leave();
    return 0;
}

static int watch(void *data) { (void)data; for (Page *p = pages; p; p = p->next) wf_watch(p); return 1; }

// A menu, a list or a tooltip of GTK would be a window of its own. So no window can be shown, but for the kind that is only memory.
static void stay_hidden(Object *w) { (void)w; }
static void no_windows(void) {
    enum { SHOW = 160 };
    uint8_t *type = g_type_class_ref(gtk_window_get_type());
    void (*f)(Object *) = stay_hidden;
    if (type) memcpy(type + SHOW, &f, sizeof f);
}

// /dev/dri/renderD128 and so on.
static bool has_graphics_card(void) {
    DIR *all = opendir("/dev/dri");
    bool found = false;
    for (struct dirent *e; all && (e = readdir(all));) found = found || !strncmp(e->d_name, "renderD", 7);
    if (all) closedir(all);
    return found;
}

static const char *begin(bool for_pictures) {
    const char *name = wf_load();
    if (name) return name;
    unsetenv("GTK_MODULES");
    setenv("NO_AT_BRIDGE", "1", 1);
    setenv("GTK_USE_PORTAL", "0", 1);
    // A page needs no other program of the session. And a closed room waits for a portal that does not start.
    setenv("DBUS_SESSION_BUS_ADDRESS", "disabled:", 1);
    // Without one WebKit would paint with a graphics card made of software, which takes 18 MB more for each page.
    if (!has_graphics_card()) setenv("WEBKIT_SKIA_ENABLE_CPU_RENDERING", "1", 0);
    // On the screen of the person a picture has the letters of the widgets. A page for a picture also does without one.
    bool screen = (getenv("DISPLAY") || getenv("WAYLAND_DISPLAY")) && gtk_init_check(NULL, NULL);
    if (!screen && !(for_pictures && wf_no_screen() && gtk_init_check(NULL, NULL))) return "there is no screen";
    // GTK takes the language of the person. But numbers go to agent/*.js and back as text, with a point.
    setlocale(LC_NUMERIC, "C");
    no_windows();
    wf_hear_copies(for_pictures);
    // GTK asks the X server about our windows, which it does not know. One such error would end the program.
    gdk_error_trap_push();
    return NULL;
}

_Noreturn void wf_help(void) {
    bool for_pictures = !strcmp(getenv(HELPER), PICTURES);
    for_panels = !strcmp(getenv(HELPER), TABS);
    if (for_panels) old_umask = umask(077);
    unsetenv(HELPER);
    prctl(PR_SET_NAME, "webferatu");
    fcntl(SOCKET, F_SETFD, FD_CLOEXEC);
    int nowhere = open("/dev/null", O_RDWR | O_CLOEXEC);
    dup2(nowhere, 0); dup2(nowhere, 1);
    if (!getenv("WEBFERATU_LOUD")) dup2(nowhere, 2);
    missing = begin(for_pictures);
    if (missing) {
        fcntl(SOCKET, F_SETFL, fcntl(SOCKET, F_GETFL) & ~O_NONBLOCK);
        for (;;) { fd_set in; FD_ZERO(&in); FD_SET(SOCKET, &in); if (select(SOCKET + 1, &in, NULL, NULL, NULL) < 0 || !listen_once()) _exit(0); }
    }
    g_unix_fd_add(SOCKET, G_IN | G_HUP | G_ERR, arrives, NULL);
    g_timeout_add(5000, watch, NULL);
    enum { FIRST_OF_ALL = -100 };
    g_timeout_add_full(FIRST_OF_ALL, 250, look_again, NULL, NULL);
    gtk_main();
    _exit(0);
}
