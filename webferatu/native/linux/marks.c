// Above the picture of a page, so the page knows nothing of it: a frame around what the person points at, or the pointer of an agent and a frame around what it uses.
#include "panel.h"
#include <math.h>

static const double POINTER[][2] = { { 0, 0 }, { 0, 19 }, { 4.6, 14.6 }, { 7.8, 21.5 }, { 11, 20 }, { 7.9, 13.4 }, { 14, 13 } };
enum { FRAME = 1, AND_POINTER, LINE_IS = 2 };

static void frame(void *c, double x, double y, double w, double h, double thick, bool soft) {
    cairo_set_source_rgba(c, 10 / 255.0, 132 / 255.0, 1, 0.15);
    if (soft) { cairo_rectangle(c, x, y, w, h); cairo_fill(c); }
    cairo_set_source_rgba(c, 10 / 255.0, 132 / 255.0, 1, 1);
    const double all[][4] = { { x, y, w, thick }, { x, y + h - thick, w, thick }, { x, y, thick, h }, { x + w - thick, y, thick, h } };
    for (int i = 0; i < 4; i++) { cairo_rectangle(c, all[i][0], all[i][1], all[i][2], all[i][3]); cairo_fill(c); }
}

// On whole pixels.
void wf_draw_marks(Page *p, void *c) {
    Panel *q = p->panel;
    double s = p->scale, x = round(q->marks.x * s), y = round(q->marks.y * s);
    frame(c, x, y, round((q->marks.x + q->marks.w) * s) - x, round((q->marks.y + q->marks.h) * s) - y, LINE_IS * s, q->marks.what == FRAME);
    if (q->marks.what != AND_POINTER) return;
    for (size_t i = 0; i < sizeof POINTER / sizeof *POINTER; i++) cairo_line_to(c, (q->marks.at_x + POINTER[i][0]) * s, (q->marks.at_y + POINTER[i][1]) * s);
    cairo_close_path(c);
    cairo_set_source_rgba(c, 0, 102 / 255.0, 1, 1);
    cairo_fill_preserve(c);
    cairo_set_source_rgba(c, 1, 1, 1, 1);
    cairo_set_line_width(c, 1.5 * s);
    cairo_stroke(c);
}

static void dirty(Page *p) {
    enum { AROUND = 30 };
    Panel *q = p->panel;
    if (!q->marks.what) return;
    bool pointer = q->marks.what == AND_POINTER;
    double s = p->scale, x = q->marks.x, y = q->marks.y, r = x + q->marks.w, d = y + q->marks.h;
    if (pointer) { x = fmin(x, q->marks.at_x); y = fmin(y, q->marks.at_y); r = fmax(r, q->marks.at_x); d = fmax(d, q->marks.at_y); }
    wf_soil(p, (Box){ (int)((x - 2) * s), (int)((y - 2) * s), (int)((r - x + AROUND) * s), (int)((d - y + AROUND) * s) });
}

void wf_mark(Page *p, int what, const double *n) {
    Panel *q = p->panel;
    if (!what && !q->marks.what) return;
    dirty(p);
    q->marks.what = what; q->marks.x = n[0]; q->marks.y = n[1]; q->marks.w = n[2]; q->marks.h = n[3]; q->marks.at_x = n[4]; q->marks.at_y = n[5];
    dirty(p);
    wf_paint(p);
}
