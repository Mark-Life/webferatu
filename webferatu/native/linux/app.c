// What Blood calls. Each window with widgets has a helper process.
#define _GNU_SOURCE
#include "app.h"
#include <fcntl.h>
#include <math.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/timerfd.h>
#include <sys/wait.h>
#include <unistd.h>

// Cairo has no picture that is higher.
enum { HIGHEST = 32000 };

static Window *windows;
static Slot *slots;
static uint64_t lives;
static pid_t old[64];

Slot *wf_slots(void) { return slots; }
Window *wf_window(uint64_t id) { Window *w = windows; while (w && w->id != id) w = w->next; return w; }
Slot *wf_living(uint64_t life) { Slot *s = slots; while (s && (s->life != life || s->ended)) s = s->next; return s; }
static Slot *find(uint64_t window, uint32_t n) { Slot *s = slots; while (s && (s->window != window || s->n != n)) s = s->next; return s; }
static Slot *alive(uint64_t window, uint32_t n) { Slot *s = find(window, n); return s && !s->dead && !s->ended && s->in ? s : NULL; }

// The app may hold keys and passwords in its environment. A page that breaks out of WebKit finds only these there.
static bool is_for_helper(const char *v) {
    static const char *const BEGINS[] = { "LC_", "XDG_", "GDK_", "GTK_", "GIO_", "GSETTINGS_", "GST_", "WEBKIT_", "WEBFERATU_", "FONTCONFIG_", "FREETYPE_", "LIBGL_", "MESA_", "GALLIUM_", "LP_", "EGL_", "__EGL_", "__GLX_", "__NV_", "VK_", "LIBVA_", "PULSE_", "PIPEWIRE_" };
    static const char *const NAMES[] = { "DISPLAY", "WAYLAND_DISPLAY", "XAUTHORITY", "HOME", "USER", "LOGNAME", "PATH", "LANG", "LANGUAGE", "TZ", "TZDIR", "TMPDIR", "LD_LIBRARY_PATH", "LD_PRELOAD", "DRI_PRIME", "ICU_DATA", "SSL_CERT_FILE", "SSL_CERT_DIR", "SNAP", "SNAP_NAME", "SNAP_INSTANCE_NAME", "FLATPAK_ID", "http_proxy", "https_proxy", "ftp_proxy", "all_proxy", "no_proxy", "HTTP_PROXY", "HTTPS_PROXY", "FTP_PROXY", "ALL_PROXY", "NO_PROXY" };
    for (size_t i = 0; i < sizeof BEGINS / sizeof *BEGINS; i++) if (!strncmp(v, BEGINS[i], strlen(BEGINS[i]))) return true;
    for (size_t i = 0; i < sizeof NAMES / sizeof *NAMES; i++) { size_t n = strlen(NAMES[i]); if (!strncmp(v, NAMES[i], n) && v[n] == '=') return true; }
    return false;
}

// The helper is this same program, so it must not get as far as its `main`.
__attribute__((constructor)) static void maybe_help(void) { if (getenv(HELPER)) wf_help(); }

static void bury(pid_t pid) {
    for (int i = 0; i < 64; i++) if (old[i] && waitpid(old[i], NULL, WNOHANG)) old[i] = 0;
    for (int i = 0; i < 64 && pid > 0; i++) if (!old[i]) { old[i] = pid; return; }
}

static pid_t start(int line) {
    size_t count = 0;
    while (environ[count]) count++;
    char **env = calloc(count + 2, sizeof *env);
    if (!env) return -1;
    size_t at = 0;
    for (size_t i = 0; i < count; i++) if (is_for_helper(environ[i])) env[at++] = environ[i];
    env[at] = HELPER "=1";
    posix_spawn_file_actions_t files;
    posix_spawnattr_t how;
    sigset_t none, all;
    sigemptyset(&none); sigfillset(&all);
    posix_spawn_file_actions_init(&files);
    posix_spawn_file_actions_adddup2(&files, line, SOCKET);
    posix_spawn_file_actions_addclosefrom_np(&files, SOCKET + 1);
    posix_spawnattr_init(&how);
    posix_spawnattr_setsigmask(&how, &none);
    posix_spawnattr_setsigdefault(&how, &all);
    // A group of its own: Control-C in a terminal is for the app.
    posix_spawnattr_setpgroup(&how, 0);
    posix_spawnattr_setflags(&how, POSIX_SPAWN_SETSIGMASK | POSIX_SPAWN_SETSIGDEF | POSIX_SPAWN_SETPGROUP);
    pid_t pid = -1;
    char *const args[] = { "webferatu-helper", NULL };
    if (posix_spawn(&pid, "/proc/self/exe", &files, &how, args, env)) pid = -1;
    posix_spawn_file_actions_destroy(&files);
    posix_spawnattr_destroy(&how);
    free(env);
    return pid;
}

static Window *window_of(uint64_t id) {
    Window *w = wf_window(id);
    if (w || !id) return w;
    int ends[2];
    w = calloc(1, sizeof *w);
    if (!w || socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, ends)) { free(w); return NULL; }
    w->pid = start(ends[1]);
    close(ends[1]);
    if (w->pid <= 0) { close(ends[0]); free(w); return NULL; }
    w->id = id;
    w->wire = (Wire){ .fd = ends[0], .give = -1 };
    w->watch = blood_ui_watch_fd(id, ends[0], 0);
    w->timer = timerfd_create(CLOCK_MONOTONIC, TFD_CLOEXEC | TFD_NONBLOCK);
    w->timer_watch = blood_ui_watch_fd(id, w->timer, 0);
    w->next = windows; windows = w;
    return w;
}

static void send_text(Slot *s, Head h, const void *text) {
    if (!s || !s->in) return;
    h.n = (uint32_t)s->life;
    wf_send(&s->in->wire, h, text, -1);
    wf_flush(&s->in->wire);
}

void wf_tell(Slot *s, uint32_t kind, double a, double b, double c, double d) { send_text(s, (Head){ 0, kind, 0, a, b, c, d }, NULL); }

static void no_tiles(Slot *s) {
    for (int i = 0; i < s->tile_count; i++) blood_ui_image_release(s->window, s->tiles[i]);
    free(s->tiles);
    s->tiles = NULL; s->tile_count = 0; s->drawn_w = s->drawn_h = 0;
}

static void no_picture(Slot *s) { if (s->shared) munmap((void *)s->shared, s->shared_room); s->shared = NULL; s->shared_room = 0; }

static void lets_go(Slot *s) {
    Window *w = s->in;
    no_picture(s);
    if (!w) return;
    if (w->keys == s->life) wf_let_go(w);
    if (w->over == s->life) w->over = 0;
    if (w->pressed == s->life) w->pressed = 0;
}

static void stop(Slot *s, int why) {
    if (s->dead) return;
    if (why != HUNG) { s->dead = true; lets_go(s); }
    wf_note(s, STOPPED, why, 0, 0, 0, NULL, 0);
    if (why != HUNG) no_tiles(s);
}

static void copied(Window *w, Head h, const char *text) {
    free(w->copied);
    w->copied = NULL;
    if (h.a && h.len) w->copied = strndup(text, h.len);
    else if (h.len) blood_ui_clipboard_write(w->id, (const uint8_t *)text, h.len);
}

// A copy can be on its way while the last widget closes.
static void last_copy(Window *w) {
    enum { ENOUGH = 8 << 20 };
    wf_receive(&w->wire, ENOUGH);
    size_t at = 0; Head h; const char *text;
    while (wf_first(&w->wire, &h, &text, &at)) if (h.kind == COPIED) copied(w, h, text);
    for (int fd; (fd = wf_take_fd(&w->wire)) >= 0;) close(fd);
}

// The window is over, or its helper is.
static void window_ends(Window *w) {
    for (Window **at = &windows; *at; at = &(*at)->next) if (*at == w) { *at = w->next; break; }
    if (w->watch) blood_ui_unwatch_fd(w->watch);
    if (w->timer_watch) blood_ui_unwatch_fd(w->timer_watch);
    for (Slot *s = slots; s; s = s->next) if (s->in == w) { stop(s, CRASHED); s->in = NULL; }
    last_copy(w);
    if (w->copied) blood_ui_clipboard_write(w->id, (const uint8_t *)w->copied, strlen(w->copied));
    free(w->copied);
    close(w->timer);
    close(w->wire.fd);
    free(w->wire.in); free(w->wire.out);
    free(w->covers);
    bury(w->pid);
    free(w);
}

// A change of a few lines sends only the images that they are in.
static void painted(Slot *s, Head h) {
    int w = (int)h.a, high = (int)h.b, from = (int)h.c, to = (int)h.d;
    bool good = s->shared && w > 0 && high > 0 && w <= HIGHEST && high <= HIGHEST && (size_t)w * (size_t)high * 4 <= s->shared_room;
    int count = good ? (high + TILE - 1) / TILE : 0;
    bool other = w != s->drawn_w || high != s->drawn_h;
    uint64_t *tiles = good ? calloc((size_t)count, sizeof *tiles) : NULL;
    if (tiles) {
        for (int i = s->tile_count; i-- > count;) blood_ui_image_release(s->window, s->tiles[i]);
        for (int i = 0; i < count; i++) {
            int top = i * TILE, rows = high - top < TILE ? high - top : TILE;
            tiles[i] = i < s->tile_count ? s->tiles[i] : 0;
            if (!other && tiles[i] && (top >= to || top + rows <= from)) continue;
            uint64_t id = blood_ui_image(s->window, tiles[i], s->shared + (size_t)top * (size_t)w * 4, (uint64_t)w * (uint64_t)rows * 4, (uint64_t)w, (uint64_t)rows);
            if (id != tiles[i]) { other = true; tiles[i] = id; }
        }
        free(s->tiles);
        s->tiles = tiles; s->tile_count = count; s->drawn_w = w; s->drawn_h = high;
    }
    // The next picture comes only after that: one out of sight waits with the one that it has.
    s->late = s->part.w <= 0 || s->part.h <= 0;
    if (!s->late) wf_tell(s, TAKEN, 0, 0, 0, 0);
    if (!tiles) return;
    if (!other) { wf_note(s, REDRAWN, 0, 0, 0, 0, NULL, 0); return; }
    char *names = malloc((size_t)count * 21 + 1);
    size_t at = 0;
    for (int i = 0; names && i < count; i++) at += (size_t)sprintf(names + at, i ? " %llu" : "%llu", (unsigned long long)tiles[i]);
    wf_note(s, DRAWN, w, high, s->scale, 0, names, at);
    free(names);
}

static void buffer(Slot *s, Head h, int fd) {
    size_t room = h.b > 0 ? (size_t)h.b : 0;
    void *at = fd >= 0 && room ? mmap(NULL, room, PROT_READ, MAP_SHARED, fd, 0) : MAP_FAILED;
    if (fd >= 0) close(fd);
    no_picture(s);
    if (at != MAP_FAILED) { s->shared = at; s->shared_room = room; }
}

static void hear(Window *w, Head h, const char *text) {
    if (h.kind == COPIED) { copied(w, h, text); return; }
    Slot *s = slots;
    while (s && ((uint32_t)s->life != h.n || s->in != w)) s = s->next;
    if (h.kind == BUFFER) { int fd = wf_take_fd(&w->wire); if (s && !s->dead) buffer(s, h, fd); else if (fd >= 0) close(fd); return; }
    if (!s || s->dead) return;
    switch (h.kind) {
        case PAINTED: painted(s, h); return;
        case CURSOR: w->cursor = (uint32_t)h.a; if (w->over == s->life) blood_ui_set_cursor(w->id, w->cursor); return;
        case LEAVES: if (w->keys == s->life) wf_let_go(w); return;
        case STOPPED: stop(s, (int)h.a); return;
        case DROPPED: lets_go(s); s->ended = true; break;
        case HEIGHT: s->sized = true; s->wide = h.b; break;
        case TOUCHED: if (s->touched) return; s->touched = true; break;
        default: break;
    }
    if (h.kind < BUFFER) wf_note(s, h.kind, h.a, h.b, h.c, h.d, text, h.len);
}

void wf_pump(Window *w) {
    enum { AT_ONCE = 8 << 20 };
    uint64_t rang;
    if (w->timer >= 0 && read(w->timer, &rang, sizeof rang) > 0) blood_ui_rearm_fd(w->timer_watch);
    wf_flush(&w->wire);
    wf_receive(&w->wire, AT_ONCE);
    size_t at = 0; Head h; const char *text;
    while (wf_first(&w->wire, &h, &text, &at)) hear(w, h, text);
    wf_done(&w->wire, at);
    if (w->wire.over) { window_ends(w); blood_linux_wake_ui(); return; }
    blood_ui_rearm_fd(w->watch);
}

static double scale_of(uint64_t window) {
    union { _Alignas(16) uint8_t all[256]; float numbers[64]; } about = { 0 };
    enum { SCALE = 14 };
    float scale = blood_ui_window_display(window, about.all, 1) ? about.numbers[SCALE] : 1;
    return scale > 0 ? scale : 1;
}

static void stand(Slot *s) {
    if (s->dead || s->ended || !s->zoom || !s->in) return;
    enum { NEAR = 1500 };
    double scale = scale_of(s->window), dots = scale * s->zoom;
    int w = (int)lround(s->page.w * scale), h = s->sized ? (int)lround(s->page.h * scale) : (int)lround(FIRST * dots);
    if (h > HIGHEST) h = HIGHEST;
    // A hidden page does not measure itself. One near the screen stays awake, so it has its picture when it comes in.
    bool some = s->part.w > 0 && s->part.h > 0, awake = !s->sized || some || (s->page.y + s->page.h > -NEAR && s->page.y < 2 * NEAR);
    bool same = w == s->w && h == s->h && dots == s->dots;
    if (s->late && (some || !same)) { s->late = false; wf_tell(s, TAKEN, 0, 0, 0, 0); }
    if (same && awake == s->seen) return;
    s->w = w; s->h = h; s->dots = dots; s->scale = scale; s->seen = awake;
    wf_tell(s, STAND, w, h, dots, awake);
}

uint32_t webferatu_open(uint64_t window, uint32_t n, const uint8_t *page, size_t len, uint32_t network, uint32_t localhost, uint32_t dark, float room, float scale) {
    (void)scale;
    Window *w = room > 0 ? NULL : window_of(window);
    Slot *s = w ? find(window, n) : NULL;
    if (!w || (s && !s->ended)) return 0;
    // One that was dropped keeps its last picture until the new page has one.
    if (!s) {
        s = calloc(1, sizeof *s);
        if (!s) return 0;
        Slot **at = &slots;
        while (*at) at = &(*at)->next;
        *at = s;
    }
    *s = (Slot){ .next = s->next, .life = ++lives, .window = window, .n = n, .in = w, .ground = -2, .tiles = s->tiles, .tile_count = s->tile_count, .drawn_w = s->drawn_w, .drawn_h = s->drawn_h };
    send_text(s, (Head){ 0, OPEN, len, (network ? NETWORK : 0) | (localhost ? LOCALHOST : 0) | (dark ? DARK : 0), 0, 0, 0 }, page);
    return 1;
}

void webferatu_close(uint64_t window, uint32_t n) {
    wf_forget(window, n);
    Slot *s = find(window, n);
    if (!s) return;
    if (!s->dead && !s->ended) wf_tell(s, CLOSE, 0, 0, 0, 0);
    for (Slot **at = &slots; *at; at = &(*at)->next) if (*at == s) { *at = s->next; break; }
    Window *w = s->in;
    lets_go(s);
    no_tiles(s);
    free(s);
    for (Slot *o = slots; o; o = o->next) if (o->in == w) return;
    if (w) window_ends(w);
}

void webferatu_drop(uint64_t window, uint32_t n, const uint8_t *color, size_t len) {
    (void)color; (void)len;
    Slot *s = alive(window, n);
    if (s && s->touched) wf_note(s, STAYS, 0, 0, 0, 0, NULL, 0); else if (s) wf_tell(s, END, 0, 0, 0, 0);
}

void webferatu_place(uint64_t window, uint32_t n, const Rect4 *page, const Rect4 *shown, float radius, float zoom, float view) {
    (void)view;
    Slot *s = find(window, n);
    if (!s) return;
    s->page = *page; s->part = *shown; s->radius = radius; s->zoom = zoom;
    stand(s);
}

void webferatu_hide(uint64_t window, uint32_t n) {
    Slot *s = alive(window, n);
    if (!s) return;
    s->part = (Rect4){ 0 };
    if (!s->seen || !s->sized) return;
    s->seen = false;
    wf_tell(s, STAND, s->w, s->h, s->dots, 0);
}

void webferatu_settle(uint64_t window, uint32_t nearest, float again) {
    (void)nearest;
    Window *w = wf_window(window);
    if (!w || again <= 0) return;
    long ns = (long)(again * 1e9f) + 1000000;
    timerfd_settime(w->timer, 0, &(struct itimerspec){ .it_value = { ns / 1000000000, ns % 1000000000 } }, NULL);
}

void webferatu_covers(uint64_t window, const Rect4 *rects, size_t count) {
    Window *w = wf_window(window);
    if (!w) return;
    Rect4 *all = count ? realloc(w->covers, count * sizeof *all) : w->covers;
    if (count && !all) return;
    w->covers = all; w->cover_count = (uint32_t)count;
    if (count) memcpy(all, rects, count * sizeof *all);
}

// What `ui` has painted behind the widget, as 0xRRGGBB, or -1 when that is clear. Text looks right only on the color that it stands on.
void webferatu_ground(uint64_t window, uint32_t n, int64_t color) {
    Slot *s = alive(window, n);
    if (!s || s->ground == color) return;
    s->ground = color;
    wf_tell(s, GROUND, (double)(color >> 16 & 255) / 255, (double)(color >> 8 & 255) / 255, (double)(color & 255) / 255, color < 0 ? 0 : 1);
}

void webferatu_unfocus(uint64_t window) { Window *w = wf_window(window); if (w && w->keys) wf_let_go(w); }

// No pictures for a model yet: the answer is `NotSupported`.
void webferatu_picture(uint64_t window, uint32_t n, float within, const uint8_t *color, size_t len) {
    enum { NOT_HERE = 6 };
    (void)within; (void)color; (void)len;
    Slot *s = find(window, n);
    if (s) wf_note(s, PICTURE, 0, 0, NOT_HERE, 0, NULL, 0);
}

static void say(uint64_t window, uint32_t n, uint32_t kind, double a, const uint8_t *text, size_t len) { send_text(alive(window, n), (Head){ 0, kind, len, a, 0, 0, 0 }, text); }
void webferatu_style(uint64_t window, uint32_t n, const uint8_t *css, size_t len, uint32_t dark) { say(window, n, STYLE, dark, css, len); }
void webferatu_tell(uint64_t window, uint32_t n, const uint8_t *json, size_t len) { say(window, n, TELL, 0, json, len); }
void webferatu_run(uint64_t window, uint32_t n, const uint8_t *script, size_t len, uint32_t ticket) {
    Slot *s = alive(window, n);
    if (s && ticket) s->owed++;
    say(window, n, RUN, ticket, script, len);
}
