// Linux: what stands on the screen of an X server, and input as from a person. The libraries of X are loaded, so a build needs none.
#include "../../webferatu/native/linux/app.h"
#include "linux.h"
#include <dirent.h>
#include <dlfcn.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

typedef void Display;
typedef unsigned long XWindow;
typedef struct { int width, height, xoffset, format; char *data; } Image;
typedef struct { int x, y, width, height, border, depth; void *visual; XWindow root; int class, gravity, gravity2, store; unsigned long planes, pixel; int under; unsigned long map; int installed, state; long a, b, c; int override; void *screen; } Attributes;
#define CALLS(F) F(XOpenDisplay) F(XDefaultRootWindow) F(XSync) F(XFree) F(XInitThreads) F(XQueryTree) F(XGetWindowAttributes) F(XTranslateCoordinates) F(XInternAtom) F(XGetWindowProperty) F(XGetImage) F(XGetPixel) F(XDestroyImage) F(XSetInputFocus) F(XGetInputFocus) F(XRaiseWindow) F(XKeysymToKeycode) F(XSetErrorHandler) F(XTestFakeMotionEvent) F(XTestFakeButtonEvent) F(XTestFakeKeyEvent)
#define DECLARE(name) static void *name##_;
CALLS(DECLARE)
#define CALL(R, name, types, ...) ((R (*) types)name##_)(__VA_ARGS__)
static Display *x;
static XWindow root;
static int calm(Display *d, void *e) { (void)d; (void)e; return 0; }
static bool begin(void) {
    if (x) return true;
    dlopen("libX11.so.6", RTLD_NOW | RTLD_GLOBAL);
    dlopen("libXtst.so.6", RTLD_NOW | RTLD_GLOBAL);
#define LOAD(name) if (!(name##_ = dlsym(RTLD_DEFAULT, #name))) { fprintf(stderr, "no %s\n", #name); return false; }
    CALLS(LOAD)
    CALL(int, XInitThreads, (void));
    CALL(void *, XSetErrorHandler, (int (*)(Display *, void *)), calm);
    x = CALL(Display *, XOpenDisplay, (const char *), NULL);
    if (x) root = CALL(XWindow, XDefaultRootWindow, (Display *), x);
    signal(SIGPIPE, SIG_IGN);
    return x;
}

static bool seen(Display *d, XWindow w, Attributes *a) { enum { VIEWABLE = 2 }; return CALL(int, XGetWindowAttributes, (Display *, XWindow, Attributes *), d, w, a) && a->state == VIEWABLE && a->width > 20; }
static bool is_ours(Display *d, XWindow w) {
    unsigned long kind, count, rest; int format; unsigned char *data = NULL;
    unsigned long name = CALL(unsigned long, XInternAtom, (Display *, const char *, int), d, "_NET_WM_PID", 0);
    CALL(int, XGetWindowProperty, (Display *, XWindow, unsigned long, long, long, int, unsigned long, unsigned long *, int *, unsigned long *, unsigned long *, unsigned char **), d, w, name, 0, 1, 0, 0, &kind, &format, &count, &rest, &data);
    bool ours = data && count && *(unsigned long *)data == (unsigned long)getpid();
    if (data) CALL(int, XFree, (void *), data);
    return ours;
}
// The window of this program that can be seen. `count`: all that stand on the screen, each with what is in it as one.
static XWindow find(Display *d, XWindow in, uint32_t *count) {
    XWindow r, up, *all = NULL, found = 0; unsigned n = 0; Attributes a;
    CALL(int, XQueryTree, (Display *, XWindow, XWindow *, XWindow *, XWindow **, unsigned *), d, in, &r, &up, &all, &n);
    for (unsigned i = 0; i < n; i++) {
        if (!seen(d, all[i], &a)) continue;
        if (count) ++*count;
        if (!found) found = is_ours(d, all[i]) ? all[i] : find(d, all[i], NULL);
    }
    if (all) CALL(int, XFree, (void *), all);
    return found;
}
static XWindow window(void) { return begin() ? find(x, root, NULL) : 0; }

uint32_t check_mac(void) { return 3; }
uint64_t linux_app;
void check_front(uint64_t h) {
    linux_app = h;
    for (int i = 0; i < 50 && !window(); i++) usleep(20000);
    enum { TO_PARENT = 2 };
    CALL(int, XRaiseWindow, (Display *, XWindow), x, window());
    CALL(int, XSetInputFocus, (Display *, XWindow, int, unsigned long), x, window(), TO_PARENT, 0);
    CALL(int, XSync, (Display *, int), x, 0);
}
uint32_t check_visible(uint64_t h) { XWindow w = 0; int how; if (!begin()) return 0; CALL(int, XGetInputFocus, (Display *, XWindow *, int *), x, &w, &how); return w == window(); }
// A widget has the keys.
uint32_t check_focused(uint64_t h) { Window *w = wf_window(h); return w && w->keys; }
static Slot *last_slot(uint64_t h) { Slot *found = NULL; for (Slot *s = wf_slots(); s; s = s->next) if (s->window == h && !s->tab) found = s; return found; }
float check_where(uint64_t h, uint32_t what) {
    Slot *s = last_slot(h);
    return s ? (const float[]){ s->page.x, s->page.y, s->page.w, s->page.h }[what & 3] : -1;
}

static void point(float px, float py, int *sx, int *sy) { XWindow in; *sx = *sy = 0; CALL(int, XTranslateCoordinates, (Display *, XWindow, XWindow, int, int, int *, int *, XWindow *), x, window(), root, (int)px, (int)py, sx, sy, &in); }
static void move(float px, float py) { int sx, sy; point(px, py, &sx, &sy); CALL(int, XTestFakeMotionEvent, (Display *, int, int, int, unsigned long), x, -1, sx, sy, 0); }
static void button(unsigned which, int down) { CALL(int, XTestFakeButtonEvent, (Display *, unsigned, int, unsigned long), x, which, down, 0); }
static void press_key(unsigned long name, int down) { CALL(int, XTestFakeKeyEvent, (Display *, unsigned, int, unsigned long), x, CALL(uint8_t, XKeysymToKeycode, (Display *, unsigned long), x, name), down, 0); }
// Until the server has done it: a person never presses in the same moment as the pointer arrives.
static void send(void) { CALL(int, XSync, (Display *, int), x, 0); }
// kind: 0 down, 1 moved, 2 up.
void check_mouse(uint64_t h, float px, float py, uint32_t kind) { if (!begin()) return; move(px, py); if (kind != 1) button(1, kind == 0); send(); }
// 120 is one notch. Sideways is a wheel with Shift: `ui` does not tell of another.
void check_wheel(uint64_t h, float px, float py, int32_t right, int32_t down, uint32_t phase) {
    enum { SHIFT_KEY = 0xffe1, UP = 4, DOWN = 5 };
    if (!begin()) return;
    move(px, py);
    int32_t by = right ? right : down;
    if (right) press_key(SHIFT_KEY, 1);
    for (int32_t i = 0; i < abs(by); i += 120) { button(by > 0 ? DOWN : UP, 1); button(by > 0 ? DOWN : UP, 0); }
    if (right) press_key(SHIFT_KEY, 0);
    send();
}
// `letter`: a capital, 13 or 27. `command` 1: with Control.
void check_key(uint64_t h, uint32_t letter, uint32_t code, uint32_t command) {
    enum { CONTROL_KEY = 0xffe3 };
    if (!begin()) return;
    unsigned long name = letter < ' ' ? 0xff00 + letter : letter >= 'A' && letter <= 'Z' ? letter + 32 : letter;
    if (command) press_key(CONTROL_KEY, 1);
    press_key(name, 1); press_key(name, 0);
    if (command) press_key(CONTROL_KEY, 0);
    send();
}

static Image *image(Display *d, int sx, int sy, int w, int h) { enum { PIXMAP = 2 }; return CALL(Image *, XGetImage, (Display *, XWindow, int, int, unsigned, unsigned, unsigned long, int), d, root, sx, sy, (unsigned)w, (unsigned)h, ~0ul, PIXMAP); }
static uint32_t pixel(Image *i, int px, int py) { return CALL(unsigned long, XGetPixel, (Image *, int, int), i, px, py) & 0xffffff; }
static void drop(Image *i) { CALL(int, XDestroyImage, (Image *), i); }
uint32_t check_color(uint64_t h, float px, float py) {
    int sx, sy;
    if (!begin()) return 0;
    point(px, py, &sx, &sy);
    Image *i = image(x, sx, sy, 1, 1);
    uint32_t c = i ? pixel(i, 0, 0) : 0;
    if (i) drop(i);
    return c;
}
uint32_t check_picture(uint64_t h, const uint8_t *path, size_t len) {
    Attributes a; int sx, sy; char run[4400];
    if (!begin() || !seen(x, window(), &a)) return 0;
    point(0, 0, &sx, &sy);
    Image *i = image(x, sx, sy, a.width, a.height);
    if (!i) return 0;
    snprintf(run, sizeof run, "ffmpeg -v error -y -f rawvideo -pix_fmt rgb24 -s %dx%d -i - '%.*s'", a.width, a.height, (int)len, path);
    FILE *to = popen(run, "w");
    for (int k = 0; to && k < a.width * a.height; k++) { uint32_t c = pixel(i, k % a.width, k / a.width); fputc(c >> 16 & 255, to); fputc(c >> 8 & 255, to); fputc(c & 255, to); }
    drop(i);
    return to && pclose(to) == 0;
}

// Looks at one column of the screen as often as it can, for a widget that is all magenta and 200 points high.
static volatile int looking;
static pthread_t looker;
static uint32_t pictures, beside, most, places;
static uint32_t magenta(Display *d, uint32_t *top) {
    Attributes a; int sx, sy; XWindow in; uint32_t n = 0;
    *top = 0;
    XWindow w = find(d, root, NULL);
    if (!seen(d, w, &a)) return 0;
    CALL(int, XTranslateCoordinates, (Display *, XWindow, XWindow, int, int, int *, int *, XWindow *), d, w, root, 300, 0, &sx, &sy, &in);
    Image *i = image(d, sx, sy, 1, a.height);
    for (int k = 0; i && k < a.height; k++) if (pixel(i, 0, k) == 0xff00ff) { if (!n) *top = (uint32_t)k; n++; }
    if (i) drop(i);
    return n;
}
static void *look(void *arg) {
    Display *d = CALL(Display *, XOpenDisplay, (const char *), NULL);
    uint32_t before = 0, top;
    while (looking) {
        uint32_t n = magenta(d, &top);
        if (top != before) { places++; before = top; }
        pictures++;
        if (n < 200) { beside++; if (200 - n > most) most = 200 - n; }
        usleep(3000);
    }
    return arg;
}
uint32_t check_strips(uint64_t h, uint32_t what) {
    uint32_t top;
    if (!begin()) return 0;
    switch (what) {
        case 0: if (looking) { looking = 0; pthread_join(looker, NULL); } return 0;
        case 1: pictures = beside = most = places = 0; looking = 1; pthread_create(&looker, NULL, look, NULL); return 1;
        case 2: return pictures;
        case 3: return beside;
        case 4: return most;
        case 5: return places;
        default: return magenta(x, &top);
    }
}

// More windows on the screen than at the first call.
uint32_t check_windows(void) {
    static uint32_t first;
    uint32_t count = 0;
    if (!begin()) return 0;
    find(x, root, &count);
    if (!first) first = count;
    return count > first ? count - first : 0;
}
void check_ticks(uint64_t h) {}

static pid_t parent_of(pid_t pid, char *name) {
    char path[64]; int up = 0;
    snprintf(path, sizeof path, "/proc/%d/stat", pid);
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    if (fscanf(f, "%*d (%63[^)]) %*c %d", name, &up) != 2) up = 0;
    fclose(f);
    return up;
}
static bool is_dead(pid_t pid) {
    char path[64], how = 0;
    snprintf(path, sizeof path, "/proc/%d/stat", pid);
    FILE *f = fopen(path, "r");
    if (f && fscanf(f, "%*d (%*[^)]) %c", &how) != 1) how = 0;
    if (f) fclose(f);
    return how == 'Z';
}
// The app, or a process that it started in some way. One that lost its parent still has the group of its helper.
static bool is_in(pid_t pid, pid_t top) {
    char other[64];
    for (pid_t up = pid; up > 1; up = parent_of(up, other)) if (up == top) return true;
    return false;
}
static uint32_t megabytes_of(pid_t pid, bool own) {
    char path[64]; unsigned long all, mine = 0, shared = 0;
    snprintf(path, sizeof path, "/proc/%d/statm", pid);
    FILE *f = fopen(path, "r");
    if (f && fscanf(f, "%lu %lu %lu", &all, &mine, &shared) != 3) mine = shared = 0;
    if (f) fclose(f);
    return (uint32_t)((own ? mine - shared : mine) * (unsigned long)sysconf(_SC_PAGESIZE) >> 20);
}
uint32_t linux_megabytes(pid_t pid) { return megabytes_of(pid, false); }
static uint32_t time_of(pid_t pid) {
    char path[64]; unsigned long user = 0, kernel = 0;
    snprintf(path, sizeof path, "/proc/%d/stat", pid);
    FILE *f = fopen(path, "r");
    if (f && fscanf(f, "%*d (%*[^)]) %*c %*d %*d %*d %*d %*d %*u %*u %*u %*u %*u %lu %lu", &user, &kernel) != 2) user = kernel = 0;
    if (f) fclose(f);
    return (uint32_t)((user + kernel) * 100 / (unsigned long)sysconf(_SC_CLK_TCK));
}
// Of the pages of this helper the one that has worked most: WebKit keeps another one ready.
pid_t linux_page(pid_t helper) { return linux_child(helper, "WebKitWebProces", false); }
pid_t linux_child(pid_t helper, const char *what, bool newest) {
    DIR *all = opendir("/proc");
    pid_t best = 0;
    uint32_t most = 0;
    for (struct dirent *e; all && (e = readdir(all));) {
        pid_t pid = atoi(e->d_name); char name[64] = "";
        if (pid <= 0 || !parent_of(pid, name) || strncmp(name, what, 15) || !is_in(pid, helper)) continue;
        uint32_t worked = newest ? (uint32_t)pid : time_of(pid) + 1;
        if (worked > most) { most = worked; best = pid; }
    }
    if (all) closedir(all);
    return best;
}
bool linux_alive(pid_t pid) { return pid > 0 && !kill(pid, 0) && !is_dead(pid); }
static bool knows(pid_t pid, const uint8_t *text, size_t len) {
    static char all[1 << 20];
    char path[64];
    snprintf(path, sizeof path, "/proc/%d/environ", pid);
    FILE *f = fopen(path, "r");
    size_t n = f ? fread(all, 1, sizeof all, f) : 0;
    if (f) fclose(f);
    return n && memmem(all, n, text, len);
}
// 400 clicks where the pointer is, at moments that the app does not choose.
static void *clicks(void *unused) {
    for (int i = 0; i < 400; i++) { button(1, 1); send(); usleep(500 + i * 37 % 1500); button(1, 0); send(); usleep(500 + i * 53 % 3000); }
    return NULL;
}
static uint32_t sum_of(uint32_t what, const uint8_t *text, size_t len) {
    DIR *all = opendir("/proc");
    uint32_t sum = 0;
    for (struct dirent *e; all && (e = readdir(all));) {
        pid_t pid = atoi(e->d_name); char name[64] = "";
        if (pid <= 0 || !parent_of(pid, name) || !is_in(pid, getpid())) continue;
        if (what == PAGES) sum += !strncmp(name, "WebKitWebProces", 15);
        if (what == TIME) sum += time_of(pid);
        if (what == TIME_OF_OTHERS && pid != getpid()) sum += time_of(pid);
        if (what == KNOWS) sum += pid != getpid() && knows(pid, text, len);
        if (what == MEGABYTES) sum += linux_megabytes(pid);
        if (what == DEAD) sum += pid != getpid() && is_dead(pid);
    }
    if (all) closedir(all);
    return sum;
}
uint32_t linux_sum(uint32_t what) { return sum_of(what, NULL, 0); }
uint32_t check_linux(uint64_t h, uint32_t what, const uint8_t *text, size_t len) {
    Helper *w = wf_helper_now(h, FOR_WIDGETS);
    if (what == CLICKS) { pthread_t t; return !pthread_create(&t, NULL, clicks, NULL) && !pthread_detach(t); }
    if (what == HELPER_MEGABYTES) return w ? linux_megabytes(w->pid) : 0;
    if (what == HELPER_OWN) return w ? megabytes_of(w->pid, true) : 0;
    if (what == STOPS) return w && !kill(w->pid, SIGSTOP);
    return sum_of(what, text, len);
}
uint32_t check_busy(void) { enum { MS = 10 }; return linux_sum(TIME_OF_OTHERS) * MS; }
// Each process of a page that the helper has.
uint32_t linux_kill_pages(pid_t helper) {
    DIR *all = opendir("/proc");
    uint32_t killed = 0;
    for (struct dirent *e; all && (e = readdir(all));) {
        pid_t pid = atoi(e->d_name); char name[64] = "", other[64];
        if (pid <= 0) continue;
        pid_t up = parent_of(pid, name);
        if (strncmp(name, "WebKitWebProces", 15)) continue;
        while (up > 1 && up != helper) up = parent_of(up, other);
        if (up == helper && !kill(pid, SIGKILL)) killed++;
    }
    if (all) closedir(all);
    return killed;
}
uint32_t check_kill(uint64_t h) {
    Helper *w = NULL;
    for (Slot *s = wf_slots(); s && !w; s = s->next) if (s->window == h && s->tab) w = s->by;
    if (!w) w = wf_helper_now(h, FOR_WIDGETS);
    return w && linux_kill_pages(w->pid);
}
