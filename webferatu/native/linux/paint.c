// The picture of a page: GTK asks for it, and we have it painted into memory that the app reads too.
#define _GNU_SOURCE
#include "panel.h"
#include <math.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

static Box both(Box a, Box b) {
    if (a.w <= 0) return b;
    if (b.w <= 0) return a;
    int x = a.x < b.x ? a.x : b.x, y = a.y < b.y ? a.y : b.y;
    int r = a.x + a.w > b.x + b.w ? a.x + a.w : b.x + b.w, d = a.y + a.h > b.y + b.h ? a.y + a.h : b.y + b.h;
    return (Box){ x, y, r - x, d - y };
}

void wf_soil(Page *p, Box b) { p->dirty = both(p->dirty, b); }

static Box within(Box a, int w, int h) {
    int x = a.x < 0 ? 0 : a.x, y = a.y < 0 ? 0 : a.y, r = a.x + a.w > w ? w : a.x + a.w, d = a.y + a.h > h ? h : a.y + a.h;
    return (Box){ x, y, r > x ? r - x : 0, d > y ? d - y : 0 };
}

// A new file for each larger size: the app goes on reading the old one.
static bool share(Page *p, size_t want) {
    if (want <= p->shared_room) return true;
    size_t room = want + want / 2;
    int fd = memfd_create("webferatu-picture", MFD_CLOEXEC | MFD_ALLOW_SEALING);
    if (fd < 0) return false;
    uint8_t *at = ftruncate(fd, (off_t)room) ? MAP_FAILED : mmap(NULL, room, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (at == MAP_FAILED) { close(fd); return false; }

    fcntl(fd, F_ADD_SEALS, F_SEAL_SHRINK | F_SEAL_SEAL);
    if (p->shared) munmap(p->shared, p->shared_room);
    p->shared = at; p->shared_room = room;
    wf_say(p, BUFFER, fd, (double)room, 0, 0, NULL);
    return true;
}

static bool sized(Page *p) {
    if (p->surface && p->painted_w == p->w && p->painted_h == p->h) return true;
    if (!share(p, (size_t)p->w * (size_t)p->h * 4)) return false;
    if (p->surface) cairo_surface_destroy(p->surface);
    p->surface = cairo_image_surface_create(0, p->w, p->h);
    if (cairo_surface_status(p->surface)) { cairo_surface_destroy(p->surface); p->surface = NULL; return false; }
    p->painted_w = p->w; p->painted_h = p->h;
    p->dirty = (Box){ 0, 0, p->w, p->h };
    return true;
}

// Cairo has the colors multiplied with the alpha and blue first, `ui` wants them plain and red first.
static void convert(const uint32_t *from, uint32_t *to, int count) {
    for (int i = 0; i < count; i++) {
        uint32_t v = from[i], a = v >> 24;
        uint32_t r = v >> 16 & 255, g = v >> 8 & 255, b = v & 255;
        if (a && a < 255) { r = (r * 255 + a / 2) / a; g = (g * 255 + a / 2) / a; b = (b * 255 + a / 2) / a; }
        to[i] = a << 24 | (b & 255) << 16 | (g & 255) << 8 | (r & 255);
    }
}

void wf_paint(Page *p) {
    if (p->taken_by_app || (p->panel && p->panel->veiled) || p->w <= 0 || p->h <= 0 || !p->sized || !sized(p)) return;
    Box d = within(p->dirty, p->w, p->h);
    p->dirty = (Box){ 0 };
    if (!d.w || !d.h) return;
    double own = gtk_widget_get_scale_factor(p->view);
    void *c = cairo_create(p->surface);
    enum { SOURCE = 1, OVER = 2 };
    cairo_rectangle(c, d.x, d.y, d.w, d.h);
    cairo_clip(c);
    cairo_set_operator(c, SOURCE);
    cairo_set_source_rgba(c, p->ground.r, p->ground.g, p->ground.b, p->ground.a);
    cairo_paint(c);
    cairo_set_operator(c, OVER);
    cairo_destroy(c);
    cairo_surface_set_device_scale(p->surface, own, own);
    c = cairo_create(p->surface);
    cairo_rectangle(c, d.x / own, d.y / own, d.w / own, d.h / own);
    cairo_clip(c);
    p->painting = true;
    gtk_widget_draw(p->view, c);
    p->painting = false;
    cairo_destroy(c);
    cairo_surface_set_device_scale(p->surface, 1, 1);
    if (p->panel && p->panel->marks.what) {
        c = cairo_create(p->surface);
        cairo_rectangle(c, d.x, d.y, d.w, d.h);
        cairo_clip(c);
        wf_draw_marks(p, c);
        cairo_destroy(c);
    }
    cairo_surface_flush(p->surface);
    const uint8_t *from = cairo_image_surface_get_data(p->surface);
    int stride = cairo_image_surface_get_stride(p->surface);
    for (int y = d.y; y < d.y + d.h; y++)
        convert((const uint32_t *)(from + (size_t)y * (size_t)stride) + d.x, (uint32_t *)p->shared + (size_t)y * (size_t)p->w + d.x, d.w);
    p->taken_by_app = true;
    wf_say(p, PAINTED, p->w, p->h, d.y, d.y + d.h, NULL);
    if (p->panel) wf_first_seen(p);
}

// WebKit gives a page its next frame only after this one has been drawn. Not by GTK: it sends each to the X server, and where that is slow they pile up, 95 MB for a large one.
static void let_go_on(Page *p) {
    enum { RGB = 1 };
    void *pixel = cairo_image_surface_create(RGB, 1, 1), *c = cairo_create(pixel);
    p->painting = true;
    gtk_widget_draw(p->view, c);
    p->painting = false;
    cairo_destroy(c);
    cairo_surface_destroy(pixel);
}

// GTK wants the page in a window that nobody sees. In place of that we paint what is new.
int wf_draws(Object *view, void *cairo, Page *p) {
    if (p->painting) return 0;
    p->frames++;
    if (p->for_picture) { let_go_on(p); return 1; }
    Box r;
    if (gdk_cairo_get_clip_rectangle(cairo, &r)) {
        int own = gtk_widget_get_scale_factor(view);
        p->dirty = both(p->dirty, (Box){ r.x * own, r.y * own, r.w * own, r.h * own });
    }
    wf_paint(p);
    // Out of view we draw nothing, but a picture needs the newest.
    if (p->shots || (p->panel && p->panel->veiled)) let_go_on(p);
    return 1;
}

void *wf_whole(Page *p, Rgba ground) {
    enum { RGB = 1 };
    double own = gtk_widget_get_scale_factor(p->view);
    void *surface = cairo_image_surface_create(RGB, p->w, p->h);
    if (cairo_surface_status(surface)) { cairo_surface_destroy(surface); return NULL; }
    cairo_surface_set_device_scale(surface, own, own);
    void *c = cairo_create(surface);
    cairo_set_source_rgba(c, ground.r, ground.g, ground.b, 1);
    cairo_paint(c);
    p->painting = true;
    gtk_widget_draw(p->view, c);
    p->painting = false;
    cairo_destroy(c);
    cairo_surface_set_device_scale(surface, 1, 1);
    cairo_surface_flush(surface);
    return surface;
}

void wf_no_paint(Page *p) {
    if (p->surface) cairo_surface_destroy(p->surface);
    if (p->shared) munmap(p->shared, p->shared_room);
    p->surface = NULL; p->shared = NULL;
}
