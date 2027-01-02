// A frame above the page, in the picture tree of the app: the page cannot know of it, and it stands also when the page hangs.
#include "job.h"
#include <math.h>
#include <stdlib.h>

static const IID DXGI_DEVICE = { 0x54ec77fa, 0x1377, 0x44e6, { 0x8c, 0x32, 0x88, 0xfd, 0x5f, 0x44, 0xc8, 0x4c } };
static const IID TEXTURE = { 0x6f15aaf2, 0xd208, 0x4e89, { 0x9a, 0xb4, 0x48, 0x95, 0x35, 0xd3, 0x4f, 0x9c } };
STDAPI D3D11CreateDevice(void *adapter, int driver, HMODULE software, UINT flags, const int *levels, UINT count, UINT sdk, void **device, int *level, void **context);

enum { LOST = 39, UPDATE = 48, SURFACE = 3, BEGIN_DRAW = 3, END_DRAW = 4 };
enum { SIDE = 8 };
// Each color is a small surface that the visuals stretch. `arrow` is drawn for `arrow_dots` pixels in a point.
static void *graphics, *context, *factory, *solid, *soft, *arrow;
static double arrow_dots;
static uint32_t color;

static void *painted(const uint32_t *all, int wide, int high) {
    enum { BGRA = 87, PREMULTIPLIED = 1 };
    typedef struct { UINT left, top, front, right, bottom, back; } Box;
    void *s = NULL, *texture = NULL;
    POINT at = { 0 };
    if (FAILED(CALL(factory, SURFACE, (void *, UINT, UINT, int, int, void **), (UINT)wide, (UINT)high, BGRA, PREMULTIPLIED, &s))) return NULL;
    if (FAILED(CALL(s, BEGIN_DRAW, (void *, const RECT *, const IID *, void **, POINT *), NULL, &TEXTURE, &texture, &at))) { RELEASE(s); return NULL; }
    const Box box = { (UINT)at.x, (UINT)at.y, 0, (UINT)(at.x + wide), (UINT)(at.y + high), 1 };
    CALL(context, UPDATE, (void *, void *, UINT, const Box *, const void *, UINT, UINT), texture, 0, &box, all, (UINT)wide * 4, 0);
    RELEASE(texture);
    CALL(s, END_DRAW, (void *));
    return s;
}

static void *plain(uint32_t c) {
    uint32_t all[SIDE * SIDE];
    for (int i = 0; i < SIDE * SIDE; i++) all[i] = c;
    return painted(all, SIDE, SIDE);
}

static uint32_t clear_part(uint32_t c, double part) {
    uint32_t out = (uint32_t)(255 * part) << 24;
    for (int i = 0; i < 24; i += 8) out |= (uint32_t)((c >> i & 255) * part) << i;
    return out;
}

static bool colors_ready(void) {
    enum { HARDWARE = 1, IN_SOFTWARE = 5, WITH_BGRA = 0x20, SDK = 7, FACTORY = 7 };
    if (soft && SUCCEEDED(CALL(graphics, LOST, (void *)))) return true;
    RELEASE(arrow); RELEASE(solid); RELEASE(soft); RELEASE(factory); RELEASE(context); RELEASE(graphics);
    void *dxgi = NULL;
    for (int i = 0; i < 2 && !graphics; i++) D3D11CreateDevice(NULL, i ? IN_SOFTWARE : HARDWARE, NULL, WITH_BGRA, NULL, 0, SDK, &graphics, NULL, &context);
    if (!graphics || FAILED(QUERY(graphics, &DXGI_DEVICE, &dxgi))) return false;
    CALL(wf_device(), FACTORY, (void *, void *, void **), dxgi, &factory);
    RELEASE(dxgi);
    COLORREF c = GetSysColor(COLOR_HIGHLIGHT);
    uint32_t rgb = (uint32_t)GetRValue(c) << 16 | (uint32_t)GetGValue(c) << 8 | GetBValue(c);
    color = rgb;
    solid = factory ? plain(0xff000000 | rgb) : NULL;
    soft = solid ? plain(clear_part(rgb, 0.15)) : NULL;
    return soft != NULL;
}

// The pointer of an agent: an arrow with a white edge.
enum { EDGE = 2, ARROW_WIDE = 18, ARROW_HIGH = 26, CORNERS = 7 };
static const double SHAPE[CORNERS][2] = { { 0, 0 }, { 0, 19 }, { 4.6, 14.6 }, { 7.8, 21.5 }, { 11, 20 }, { 7.9, 13.4 }, { 14, 13 } };

static uint32_t arrow_at(double x, double y) {
    bool inside = false;
    double away = 100;
    for (int i = 0, k = CORNERS - 1; i < CORNERS; k = i++) {
        const double *a = SHAPE[i], *b = SHAPE[k], dx = b[0] - a[0], dy = b[1] - a[1];
        double along = fmin(fmax(((x - a[0]) * dx + (y - a[1]) * dy) / (dx * dx + dy * dy), 0), 1);
        away = fmin(away, hypot(x - a[0] - along * dx, y - a[1] - along * dy));
        if ((a[1] > y) != (b[1] > y) && x < dx * (y - a[1]) / dy + a[0]) inside = !inside;
    }
    return away < 0.75 ? 0xffffffff : inside ? 0xff000000 | color : 0;
}

static void *drawn_arrow(double dots) {
    enum { PARTS = 4 };
    int wide = (int)ceil(ARROW_WIDE * dots), high = (int)ceil(ARROW_HIGH * dots);
    uint32_t *all = calloc((size_t)(wide * high), sizeof *all);
    for (int i = 0; all && i < wide * high; i++) {
        uint32_t sum[4] = { 0 };
        for (int k = 0; k < PARTS * PARTS; k++) {
            uint32_t c = arrow_at((i % wide + (k % PARTS + 0.5) / PARTS) / dots - EDGE, (i / wide + (k / PARTS + 0.5) / PARTS) / dots - EDGE);
            for (int n = 0; n < 4; n++) sum[n] += c >> 8 * n & 255;
        }
        for (int n = 0; n < 4; n++) all[i] |= sum[n] / (PARTS * PARTS) << 8 * n;
    }
    void *out = all ? painted(all, wide, high) : NULL;
    free(all);
    return out;
}

// The inside first, then the four sides, then the arrow. Only the pointer of an agent has an arrow, and nothing inside.
static bool ready(Slot *s, Outline *o) {
    enum { NEAREST = 0, HARD = 1, INTERPOLATION = 11, BORDER = 12, CONTENT = 15 };
    bool agent = o == &s->panel->ghost;
    double dots = s->zoom ? s->scale / s->zoom : 0;
    if (!s->inner || dots <= 0 || !colors_ready()) return false;
    if (!o->all && FAILED(CALL(wf_device(), DEVICE_VISUAL, (void *, void **), &o->all))) return false;
    if (agent && (!arrow || arrow_dots != dots)) { RELEASE(arrow); arrow = drawn_arrow(dots); arrow_dots = dots; if (o->parts[ARROW]) CALL(o->parts[ARROW], CONTENT, (void *, void *), arrow); }
    for (int i = agent ? 1 : 0; i < (agent ? PARTS_OF_OUTLINE : ARROW); i++) {
        void *v = NULL;
        if (o->parts[i]) continue;
        if (FAILED(CALL(wf_device(), DEVICE_VISUAL, (void *, void **), &v))) return false;
        if (i != ARROW) { CALL(v, INTERPOLATION, (void *, int), NEAREST); CALL(v, BORDER, (void *, int), HARD); }
        CALL(v, CONTENT, (void *, void *), i == ARROW ? arrow : i ? solid : soft);
        CALL(o->all, VISUAL_ADD, (void *, void *, BOOL, void *), v, TRUE, NULL);
        o->parts[i] = v;
    }
    return true;
}

static void stretch(void *v, double x, double y, double w, double h) {
    typedef struct { float m[6]; } Matrix;
    const Matrix to = { { (float)(w / SIDE), 0, 0, (float)(h / SIDE), (float)x, (float)y } };
    if (v) CALL(v, VISUAL_MATRIX, (void *, const Matrix *), &to);
}

static void stand(Slot *s, Outline *o) {
    if (!o->shown || !o->all) return;
    double by = s->scale, t = fmax(1, round(2 * by / s->zoom));
    double x = round(o->at.x * by) - t, y = round(o->at.y * by) - t, w = round(o->at.w * by) + 2 * t, h = round(o->at.h * by) + 2 * t;
    CALL(o->all, VISUAL_X, (void *, float), (float)s->bounds.left);
    CALL(o->all, VISUAL_Y, (void *, float), (float)s->bounds.top);
    stretch(o->parts[0], x + t, y + t, w - 2 * t, h - 2 * t);
    stretch(o->parts[1], x, y, w, t);
    stretch(o->parts[2], x, y + h - t, w, t);
    stretch(o->parts[3], x, y + t, t, h - 2 * t);
    stretch(o->parts[4], x + w - t, y + t, t, h - 2 * t);
    if (o->parts[ARROW]) {
        double edge = EDGE * by / s->zoom;
        CALL(o->parts[ARROW], VISUAL_X, (void *, float), (float)round(o->x * by - edge));
        CALL(o->parts[ARROW], VISUAL_Y, (void *, float), (float)round(o->y * by - edge));
    }
    s->in->changed = true;
}
void wf_stand_mark(Slot *s) { if (s->panel) { stand(s, &s->panel->mark); stand(s, &s->panel->ghost); } }

static void show(Slot *s, Outline *o, bool on) {
    bool was = o->shown;
    o->shown = on && ready(s, o);
    if (o->shown != was && s->outer) {
        if (was) CALL(s->outer, VISUAL_REMOVE, (void *, void *), o->all);
        else CALL(s->outer, VISUAL_ADD, (void *, void *, BOOL, void *), o->all, TRUE, s->inner);
        s->in->changed = true;
    }
    stand(s, o);
    wf_commit(s->in);
}

void wf_mark(Slot *s, const Rect4 *at) {
    if (at) s->panel->mark.at = *at;
    show(s, &s->panel->mark, at);
}

void wf_ghost(Slot *s, const Rect4 *at, float x, float y) {
    Outline *o = &s->panel->ghost;
    if (at) { o->at = *at; o->x = x; o->y = y; }
    show(s, o, at);
}

void wf_forget_mark(Slot *s) {
    if (!s->panel) return;
    Outline *const all[] = { &s->panel->mark, &s->panel->ghost };
    for (int k = 0; k < 2; k++) {
        if (!all[k]->all) continue;
        show(s, all[k], false);
        for (int i = 0; i < PARTS_OF_OUTLINE; i++) RELEASE(all[k]->parts[i]);
        RELEASE(all[k]->all);
    }
}
