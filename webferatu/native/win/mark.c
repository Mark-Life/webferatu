// A frame above the page, in the picture tree of the app: the page cannot know of it, and it stands also when the page hangs.
#include "job.h"
#include <math.h>
#include <stdlib.h>

static const IID DXGI_DEVICE = { 0x54ec77fa, 0x1377, 0x44e6, { 0x8c, 0x32, 0x88, 0xfd, 0x5f, 0x44, 0xc8, 0x4c } };
static const IID TEXTURE = { 0x6f15aaf2, 0xd208, 0x4e89, { 0x9a, 0xb4, 0x48, 0x95, 0x35, 0xd3, 0x4f, 0x9c } };
STDAPI D3D11CreateDevice(void *adapter, int driver, HMODULE software, UINT flags, const int *levels, UINT count, UINT sdk, void **device, int *level, void **context);

enum { LOST = 39, UPDATE = 48, SURFACE = 3, BEGIN_DRAW = 3, END_DRAW = 4 };
enum { SIDE = 8 };
// Each color is a small surface that the visuals stretch.
static void *graphics, *context, *factory, *solid, *soft;

static void *painted(uint32_t color) {
    enum { BGRA = 87, PREMULTIPLIED = 1 };
    typedef struct { UINT left, top, front, right, bottom, back; } Box;
    void *s = NULL, *texture = NULL;
    POINT at = { 0 };
    uint32_t all[SIDE * SIDE];
    for (int i = 0; i < SIDE * SIDE; i++) all[i] = color;
    if (FAILED(CALL(factory, SURFACE, (void *, UINT, UINT, int, int, void **), SIDE, SIDE, BGRA, PREMULTIPLIED, &s))) return NULL;
    if (FAILED(CALL(s, BEGIN_DRAW, (void *, const RECT *, const IID *, void **, POINT *), NULL, &TEXTURE, &texture, &at))) { RELEASE(s); return NULL; }
    const Box box = { (UINT)at.x, (UINT)at.y, 0, (UINT)at.x + SIDE, (UINT)at.y + SIDE, 1 };
    CALL(context, UPDATE, (void *, void *, UINT, const Box *, const void *, UINT, UINT), texture, 0, &box, all, SIDE * 4, 0);
    RELEASE(texture);
    CALL(s, END_DRAW, (void *));
    return s;
}

static uint32_t clear_part(uint32_t c, double part) {
    uint32_t out = (uint32_t)(255 * part) << 24;
    for (int i = 0; i < 24; i += 8) out |= (uint32_t)((c >> i & 255) * part) << i;
    return out;
}

static bool colors_ready(void) {
    enum { HARDWARE = 1, IN_SOFTWARE = 5, WITH_BGRA = 0x20, SDK = 7, FACTORY = 7 };
    if (soft && SUCCEEDED(CALL(graphics, LOST, (void *)))) return true;
    RELEASE(solid); RELEASE(soft); RELEASE(factory); RELEASE(context); RELEASE(graphics);
    void *dxgi = NULL;
    for (int i = 0; i < 2 && !graphics; i++) D3D11CreateDevice(NULL, i ? IN_SOFTWARE : HARDWARE, NULL, WITH_BGRA, NULL, 0, SDK, &graphics, NULL, &context);
    if (!graphics || FAILED(QUERY(graphics, &DXGI_DEVICE, &dxgi))) return false;
    CALL(wf_device(), FACTORY, (void *, void *, void **), dxgi, &factory);
    RELEASE(dxgi);
    COLORREF c = GetSysColor(COLOR_HIGHLIGHT);
    uint32_t rgb = (uint32_t)GetRValue(c) << 16 | (uint32_t)GetGValue(c) << 8 | GetBValue(c);
    solid = factory ? painted(0xff000000 | rgb) : NULL;
    soft = solid ? painted(clear_part(rgb, 0.15)) : NULL;
    return soft != NULL;
}

// The inside first, then the four sides.
static bool mark_ready(Slot *s) {
    enum { NEAREST = 0, HARD = 1, INTERPOLATION = 11, BORDER = 12, CONTENT = 15 };
    Panel *p = s->panel;
    if (p->mark) return true;
    if (!s->inner || !colors_ready() || FAILED(CALL(wf_device(), DEVICE_VISUAL, (void *, void **), &p->mark))) return false;
    for (int i = 0; i < 5; i++) {
        void *v = NULL;
        if (FAILED(CALL(wf_device(), DEVICE_VISUAL, (void *, void **), &v))) return false;
        CALL(v, INTERPOLATION, (void *, int), NEAREST);
        CALL(v, BORDER, (void *, int), HARD);
        CALL(v, CONTENT, (void *, void *), i ? solid : soft);
        CALL(p->mark, VISUAL_ADD, (void *, void *, BOOL, void *), v, TRUE, NULL);
        p->sides[i] = v;
    }
    return true;
}

static void stretch(void *v, double x, double y, double w, double h) {
    typedef struct { float m[6]; } Matrix;
    const Matrix to = { { (float)(w / SIDE), 0, 0, (float)(h / SIDE), (float)x, (float)y } };
    CALL(v, VISUAL_MATRIX, (void *, const Matrix *), &to);
}

void wf_stand_mark(Slot *s) {
    Panel *p = s->panel;
    if (!p || !p->marks || !p->mark) return;
    double by = s->scale, t = fmax(1, round(2 * by / s->zoom));
    double x = round(p->marked.x * by) - t, y = round(p->marked.y * by) - t, w = round(p->marked.w * by) + 2 * t, h = round(p->marked.h * by) + 2 * t;
    CALL(p->mark, VISUAL_X, (void *, float), (float)s->bounds.left);
    CALL(p->mark, VISUAL_Y, (void *, float), (float)s->bounds.top);
    stretch(p->sides[0], x + t, y + t, w - 2 * t, h - 2 * t);
    stretch(p->sides[1], x, y, w, t);
    stretch(p->sides[2], x, y + h - t, w, t);
    stretch(p->sides[3], x, y + t, t, h - 2 * t);
    stretch(p->sides[4], x + w - t, y + t, t, h - 2 * t);
    s->in->changed = true;
}

void wf_mark(Slot *s, const Rect4 *at) {
    Panel *p = s->panel;
    bool was = p->marks;
    p->marks = at && mark_ready(s);
    if (p->marks) p->marked = *at;
    if (p->marks != was && s->outer) {
        if (was) CALL(s->outer, VISUAL_REMOVE, (void *, void *), p->mark);
        else CALL(s->outer, VISUAL_ADD, (void *, void *, BOOL, void *), p->mark, TRUE, s->inner);
        s->in->changed = true;
    }
    wf_stand_mark(s);
    wf_commit(s->in);
}

void wf_forget_mark(Slot *s) {
    if (!s->panel || !s->panel->mark) return;
    wf_mark(s, NULL);
    for (int i = 0; i < 5; i++) RELEASE(s->panel->sides[i]);
    RELEASE(s->panel->mark);
}
