// Linux: looks into pictures, and at the pages that nobody sees.
#include "../../webferatu/native/linux/app.h"
#include "linux.h"
#include <dlfcn.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define CAIRO(R, name, ...) static R (*name)(__VA_ARGS__); if (!name) name = dlsym(dlopen("libcairo.so.2", RTLD_NOW), #name)
typedef struct { void *surface; const uint8_t *at; int w, h, stride; bool clear; } Png;
typedef struct { const uint8_t *from; size_t len; } Rest;
static int part(void *data, uint8_t *out, unsigned count) {
    enum { GOOD = 0, READ_ERROR = 10 };
    Rest *r = data;
    if (count > r->len) return READ_ERROR;
    memcpy(out, r->from, count);
    r->from += count; r->len -= count;
    return GOOD;
}
static Png open_png(const uint8_t *png, size_t len) {
    CAIRO(void *, cairo_image_surface_create_from_png_stream, int (*)(void *, uint8_t *, unsigned), void *);
    CAIRO(int, cairo_surface_status, void *);
    CAIRO(int, cairo_image_surface_get_width, void *);
    CAIRO(int, cairo_image_surface_get_height, void *);
    CAIRO(int, cairo_image_surface_get_stride, void *);
    CAIRO(int, cairo_image_surface_get_format, void *);
    CAIRO(const uint8_t *, cairo_image_surface_get_data, void *);
    Rest r = { png, len };
    void *s = cairo_image_surface_create_from_png_stream(part, &r);
    if (cairo_surface_status(s)) return (Png){ s };
    return (Png){ s, cairo_image_surface_get_data(s), cairo_image_surface_get_width(s), cairo_image_surface_get_height(s), cairo_image_surface_get_stride(s), cairo_image_surface_get_format(s) == 0 };
}
static void close_png(Png p) { CAIRO(void, cairo_surface_destroy, void *); cairo_surface_destroy(p.surface); }
static uint32_t at(Png p, int x, int y) { return ((const uint32_t *)(const void *)(p.at + (size_t)y * (size_t)p.stride))[x]; }

// 0xRRGGBB, or 1 << 24 when there is no such pixel, and more when it is clear.
uint32_t check_pixel(const uint8_t *png, size_t len, uint32_t x, uint32_t y) {
    Png p = open_png(png, len);
    uint32_t c = 1 << 24;
    if (x < (uint32_t)p.w && y < (uint32_t)p.h) { c = at(p, (int)x, (int)y); c = p.clear && c >> 24 != 255 ? 1 << 25 : c & 0xffffff; }
    close_png(p);
    return c;
}

static int apart(uint32_t a, uint32_t b) {
    int most = 0;
    for (int i = 0; i < 24; i += 8) { int d = abs((int)(a >> i & 255) - (int)(b >> i & 255)); if (d > most) most = d; }
    return most;
}

// The percentage of pixels that differ by `more` of 255 in a color.
float check_unlike(const uint8_t *a, size_t la, const uint8_t *b, size_t lb, uint32_t more) {
    Png p = open_png(a, la), q = open_png(b, lb);
    size_t n = 0; int most = 0;
    bool same = p.at && q.at && p.w == q.w && p.h == q.h;
    for (int y = 0; same && y < p.h; y++) for (int x = 0; x < p.w; x++) { int by = apart(at(p, x, y), at(q, x, y)); n += by > (int)more; if (by > most) most = by; }
    fprintf(stderr, "       %d x %d and %d x %d: %zu pixels differ by more than %u of 255, the most by %d\n", p.w, p.h, q.w, q.h, n, more, most);
    float out = same ? 100.0f * (float)n / (float)(p.w * p.h) : 100;
    close_png(p); close_png(q);
    return out;
}

uint32_t check_unseen(uint64_t h) { (void)h; uint32_t n = 0; for (Slot *s = wf_slots(); s; s = s->next) n += s->fixed_scale > 0; return n; }
uint32_t check_kill_unseen(uint64_t h) {
    (void)h;
    uint32_t killed = 0;
    pid_t last = 0;
    for (Slot *s = wf_slots(); s; s = s->next) if (s->by && s->by->kind == FOR_PICTURES && s->by->pid != last) killed += linux_kill_pages(last = s->by->pid);
    return killed;
}
uint32_t check_on_screen(void) { return check_windows(); }

static volatile uint32_t most[2];
static void *measure(void *unused) {
    for (;; usleep(50000)) {
        uint32_t app = linux_megabytes(getpid()), all = linux_sum(MEGABYTES);
        if (app > most[0]) most[0] = app;
        if (all > most[1]) most[1] = all;
    }
    return unused;
}
// 0: this program. 1: with its helpers and all pages.
void check_measure(void) {
    static pthread_t t;
    most[0] = most[1] = 0;
    if (!t) pthread_create(&t, NULL, measure, NULL);
}
uint32_t check_most(uint32_t all) { return most[all != 0]; }
