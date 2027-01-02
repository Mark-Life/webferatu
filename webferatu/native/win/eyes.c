// What an agent sees of a page: a tree in words, a picture, and what stands at a point. What the scripts read is still what the page says of itself.
#include "job.h"
#include "../eyes_js.h"
#include <math.h>
#include <shlwapi.h>
#include <stdio.h>
#include <stdlib.h>

// As in native/eyes.m.
static const double QUIET = 0.5, AT_MOST = 3, LOADS = 10, EVERY = 0.1, ANSWERS = 4;
enum { MOST_READ = 30, DEEP = 5, BLOCK = 5000, LONGEST_ADDRESS = 300 };
enum { CUT = 1, SILENT = 2 };

typedef struct { Job *j; Slot *s; Frames f; long left; int read; uint32_t look; double until; bool cut; char *out; size_t len, room; } Look;

static void say(Look *l, const char *text, size_t len) {
    if (l->len + len + 1 > l->room) {
        size_t room = (l->len + len + 1) * 2;
        char *more = realloc(l->out, room);
        if (!more) return;
        l->out = more; l->room = room;
    }
    memcpy(l->out + l->len, text, len);
    l->len += len;
    l->out[l->len] = 0;
}
static void say_wide(Look *l, const wchar_t *text) { char *t = wf_narrow(text); if (t) say(l, t, strlen(t)); free(t); }

uint32_t wf_take_names(Slot *s) { uint32_t from = s->panel->names; s->panel->names += BLOCK; return from; }
void wf_used_names(Slot *s, uint32_t from, const wchar_t *next) { if (next && s->panel->names == from + BLOCK) s->panel->names = (uint32_t)wf_number(next); }

static bool read_frame(Look *l, int i, int spaces, int deep);

// The lines of a frame, and behind the line of each frame in it what stands there.
static void lines(Look *l, int i, const wchar_t *r, int spaces, int deep) {
    const wchar_t *frame = wf_first(wf_member(r, L"frames"));
    int n = 0, count = (int)wf_number(wf_member(r, L"count"));
    for (const wchar_t *x = wf_first(wf_member(r, L"out")); x; x = wf_next(x), n++) {
        wchar_t *line = wf_string(x);
        const wchar_t *at = wf_first(frame);
        int child = -1;
        if (at && (int)wf_number(at) == n) { child = deep < DEEP && l->read < MOST_READ ? wf_child(l->f, i, (int)wf_number(wf_next(at)), count) : -1; frame = wf_next(frame); }
        if (l->len) say(l, "\n", 1);
        for (int k = 0; k < spaces; k++) say(l, " ", 1);
        say_wide(l, line);
        if (child >= 0) {
            wchar_t *address = wf_copy(l->f.all[child].address);
            if (address && wcslen(address) > LONGEST_ADDRESS) address[LONGEST_ADDRESS] = 0;
            say(l, " ", 1);
            say_wide(l, address);
            free(address);
            l->read++;
            read_frame(l, child, spaces + (line ? (int)wcsspn(line, L" ") : 0) + 2, deep + 1);
        }
        free(line);
    }
}

static bool read_frame(Look *l, int i, int spaces, int deep) {
    Frame page = wf_page();
    uint32_t from = wf_take_names(l->s);
    char *first = wf_format("from=%u,most=%ld,look=%u", from, l->left > 0 ? l->left : 0, l->look);
    wchar_t *r = first ? wf_in(l->j, l->s, l->f.count ? &l->f.all[i] : &page, TREE_JS, first, l->until) : NULL;
    free(first);
    if (!r || !wf_goes_on(l->j)) { free(r); return false; }
    wf_used_names(l->s, from, wf_member(r, L"next"));
    l->cut = l->cut || wf_true(wf_member(r, L"cut"));
    l->left = (long)wf_number(wf_member(r, L"left"));
    lines(l, i, r, spaces, deep);
    free(r);
    return true;
}

char *wf_words(Job *j, Slot *s, uint32_t look, bool *cut, double until) {
    Look l = { .j = j, .s = s, .f = wf_frames(j, s, until), .left = LETTERS, .look = look, .until = until };
    say(&l, "", 0);
    bool good = wf_goes_on(j) && read_frame(&l, 0, 0, 0) && wf_goes_on(j) && wf_now() < until;
    wf_free_frames(l.f);
    if (cut) *cut = l.cut;
    if (good) return l.out;
    free(l.out);
    return NULL;
}

// GDI+ has its C functions only in a header for C++.
typedef struct { UINT32 version; void *debug; BOOL no_thread, no_codecs; } Start;
int __stdcall GdiplusStartup(ULONG_PTR *token, const Start *in, void *out);
int __stdcall GdipCreateBitmapFromStream(IStream *from, void **out);
int __stdcall GdipCloneBitmapAreaI(INT x, INT y, INT w, INT h, INT format, void *from, void **out);
int __stdcall GdipGetImageWidth(void *image, UINT *out);
int __stdcall GdipGetImageHeight(void *image, UINT *out);
int __stdcall GdipSaveImageToStream(void *image, IStream *to, const CLSID *encoder, const void *options);
int __stdcall GdipDisposeImage(void *image);

static uint8_t *all_of(IStream *from, size_t *len) {
    STATSTG about;
    if (FAILED(from->lpVtbl->Stat(from, &about, STATFLAG_NONAME))) return NULL;
    ULONG got = 0;
    uint8_t *out = malloc((size_t)about.cbSize.QuadPart + 1);
    from->lpVtbl->Seek(from, (LARGE_INTEGER){ 0 }, STREAM_SEEK_SET, NULL);
    if (out) from->lpVtbl->Read(from, out, (ULONG)about.cbSize.QuadPart, &got);
    *len = got;
    return out;
}

// The browser could draw only a part, but the page would get another size for that time, and hear of it.
static uint8_t *cut_out(const uint8_t *png, size_t *len, RECT r) {
    static ULONG_PTR token;
    const CLSID encoder = { 0x557cf406, 0x1a04, 0x11d3, { 0x9a, 0x73, 0x00, 0x00, 0xf8, 0x1e, 0xf3, 0x2e } };
    enum { ARGB32 = 0x26200a };
    Start start = { .version = 1 };
    void *whole = NULL, *part = NULL;
    UINT w = 0, h = 0;
    uint8_t *out = NULL;
    if (!token && GdiplusStartup(&token, &start, NULL)) return NULL;
    IStream *from = SHCreateMemStream(png, (UINT)*len), *to = SHCreateMemStream(NULL, 0);
    if (from && to && !GdipCreateBitmapFromStream(from, &whole)) {
        GdipGetImageWidth(whole, &w); GdipGetImageHeight(whole, &h);
        RECT all = { 0, 0, (LONG)w, (LONG)h }, in;
        bool some = IntersectRect(&in, &r, &all);
        if (some && !GdipCloneBitmapAreaI(in.left, in.top, in.right - in.left, in.bottom - in.top, ARGB32, whole, &part) && !GdipSaveImageToStream(part, to, &encoder, NULL)) out = all_of(to, len);
    }
    if (part) GdipDisposeImage(part);
    if (whole) GdipDisposeImage(whole);
    if (from) from->lpVtbl->Release(from);
    if (to) to->lpVtbl->Release(to);
    return out;
}

uint8_t *wf_shoot(Job *j, Slot *s, const Rect4 *part, size_t *len, double until) {
    Call c;
    wf_send(j, &c, L"", L"Page.captureScreenshot", L"{\"format\":\"png\"}");
    wf_wait_for(j, &c, 1, until);
    uint8_t *png = wf_bytes(wf_member(c.json, L"data"), len);
    wf_forget_call(&c);
    if (!png || !part || !wf_goes_on(j)) return png;
    double by = s->scale;
    uint8_t *cut = cut_out(png, len, (RECT){ (LONG)floor(part->x * by), (LONG)floor(part->y * by), (LONG)ceil((part->x + part->w) * by), (LONG)ceil((part->y + part->h) * by) });
    free(png);
    return cut;
}

wchar_t *wf_at(Job *j, Slot *s, float x, float y, bool full, Rect4 *at, Frame *in, double until) {
    double left = 0, top = 0, wide = 1, high = 1, px = x, py = y;
    Frames all = { 0 };
    Frame page = wf_page(), *f = &page;
    wchar_t *found = NULL;
    for (int deep = 0, here = 0; deep <= DEEP; deep++) {
        uint32_t from = full ? wf_take_names(s) : 0;
        char *first = wf_format("x=%.9g,y=%.9g,full=%s,top=%s,from=%u", px, py, full ? "true" : "false", here ? "false" : "true", from);
        wchar_t *r = first ? wf_in(j, s, f, AT_JS, first, until) : NULL;
        free(first);
        if (!wf_goes_on(j)) { free(r); break; }
        if (full) { char none[16]; snprintf(none, sizeof none, "%u", from); wchar_t *n = wf_wide(none, strlen(none)); const wchar_t *next = wf_member(r, L"next"); wf_used_names(s, from, next ? next : n); free(n); }
        const wchar_t *box = wf_first(wf_member(r, L"box"));
        if (box) {
            double b[4];
            for (int i = 0; i < 4; i++, box = wf_next(box)) b[i] = wf_number(box);
            *at = (Rect4){ (float)(left + b[0] * wide), (float)(top + b[1] * high), (float)(b[2] * wide), (float)(b[3] * high) };
            if (in) *in = (Frame){ .session = wf_copy(f->session), .id = f->id ? wf_copy(f->id) : NULL, .up = -1, .k = here ? f->k : -1, .count = f->count };
            found = r;
            break;
        }
        const wchar_t *o = wf_first(wf_member(r, L"out")), *z = wf_first(wf_member(r, L"scale")), *inner = wf_member(r, L"inner");
        double ox = wf_number(o), oy = wf_number(wf_next(o)), zx = wf_number(z), zy = wf_number(wf_next(z));
        int k = (int)wf_number(inner), count = (int)wf_number(wf_member(r, L"count"));
        free(r);
        if (!inner || zx <= 0 || zy <= 0) break;
        if (!all.count) all = wf_frames(j, s, until);
        here = wf_child(all, here, k, count);
        if (here < 0 || !wf_goes_on(j)) break;
        f = &all.all[here];
        px = (px - ox) / zx; py = (py - oy) / zy;
        left += ox * wide; top += oy * high; wide *= zx; high *= zy;
    }
    wf_free_frames(all);
    return found;
}

static bool rests(Slot *s, double *begun) {
    Panel *p = s->panel;
    // Its browser still starts. There is an end to that.
    if (!p->open && (s->asked_for || p->waits)) { *begun = wf_now(); return false; }
    double waited = wf_now() - *begun;
    if (p->loading || p->trouble) return waited > LOADS || (p->trouble && !p->loading);
    return waited > AT_MOST || wf_web_rests(s, QUIET);
}

static void see(Job *j, Slot *s, void *with) {
    uint32_t ticket = *(uint32_t *)with;
    double began = wf_now();
    while (!rests(s, &began)) if (!wf_pause(j, EVERY)) return;
    if (s->veiled) { wf_sight(s, SAW, ticket, 0, 0, 0, "", NULL, 0); return; }
    double until = wf_now() + ANSWERS;
    uint32_t look = ++s->panel->looks;
    bool cut = false;
    size_t len = 0;
    char *text = wf_words(j, s, look, &cut, until);
    uint8_t *png = text ? wf_shoot(j, s, NULL, &len, until) : NULL;
    // `len` is 0 without a picture.
    if (wf_goes_on(j)) wf_sight(s, SAW, ticket, png ? s->page.w : 0, png ? s->page.h : 0, (double)((cut ? CUT : 0) | (text ? (uint64_t)look << 2 : SILENT)), text ? text : "", png, len);
    free(text); free(png);
}

void webferatu_see(uint64_t window, uint32_t n, uint32_t ticket) {
    Slot *s = wf_find(window, n);
    uint32_t *with = s && s->panel ? malloc(sizeof *with) : NULL;
    if (!with) return;
    *with = ticket;
    if (!wf_job(s, see, with)) wf_sight(s, SAW, ticket, 0, 0, SILENT, "", NULL, 0);
}
