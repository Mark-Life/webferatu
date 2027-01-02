// Pictures: of a widget that is open, or of a page on a screen that is not there. The rules are those of native/picture.m.
#define _GNU_SOURCE
#include "helper.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// A page is at rest when it looked the same for `STILL` ms and `LOOKS` looks, and asked the web for nothing in that time.
// `ANSWERS` is for its last answer: one with an endless script never gives it. `DRAWS` is for the picture itself, `STARTS` for the process of the page.
enum { EVERY = 100, STILL = 500, LOOKS = 4, LOADS = 10, ANSWERS = 2000, DRAWS = 15000, STARTS = 60000, TICK = 30 };
enum { READY = 0, IS_MOVING, TIME_UP, NOW, WAITING, NO_ANSWER };
// The first three wait for the page to rest. `PAINTS`: it has its last color and size.
enum { BEGINS, RESTS, ASKED, LAST, PAINTS, PACKED };

struct Shot {
    struct Shot *next;
    // The secret of the page, which no other ever has.
    char page[33], *color;
    double within, high;
    bool done, loaded, looked;
    int phase, why, same, restless;
    // What it waits for. An answer to an older question finds nothing.
    uint32_t turn;
    uint64_t again, until, same_since, first, look, frames, traffic;
    Rgba ground;
};
typedef struct Shot Shot;
static Shot *shots;
static bool ticks;
static uint32_t turns;

// An element with the name `fonts` hides `document.fonts`, also from our scripts. So these come from the prototype.
#define OWN_JS "const own=k=>Reflect.get(Document.prototype,k,document),frames=()=>new Promise(f=>requestAnimationFrame(()=>requestAnimationFrame(f)));"
// Two frames between two looks: a page that had no time to move is not one at rest.
static const char REST_JS[] = OWN_JS "await frames();"
    "return own('readyState')!=='complete'||own('fonts').status!=='loaded'?'0':own('getAnimations').call(document).some(a=>a.playState==='running'&&a.timeline===own('timeline'))?'1':'2'";
// The color behind the page, in numbers. Then the fonts that did not load, which no event tells.
static const char LAST_JS[] = OWN_JS "await Promise.race([frames(),new Promise(f=>setTimeout(f,500))]);"
    "const c=own('createElement').call(document,'canvas').getContext('2d',{willReadFrequently:true});c.fillStyle=g;c.fillRect(0,0,1,1);c.fillStyle=v;c.fillRect(0,0,1,1);"
    "const all=[...c.getImageData(0,0,1,1).data.slice(0,3)];for(const f of own('fonts'))if(f.status==='error')all.push('font '+f.family);return all.join('\\n')";

static Page *page_of(const Shot *x) { for (Page *p = wf_pages(); p; p = p->next) if (!p->dead && !strcmp(p->secret, x->page)) return p; return NULL; }
static Shot *waits_for(uint32_t turn) { Shot *x = shots; while (x && (x->done || x->turn != turn)) x = x->next; return x; }

static void finish(Shot *x, int why, const uint8_t *png, size_t len) {
    Page *p = page_of(x);
    x->done = true;
    if (!p) return;
    wf_say_bytes(p, SHOT, png ? p->w / p->dots : 0, png ? p->h / p->dots : 0, why, 0, png, len);
    // What it says from now on is for nobody.
    if (p->for_picture) { p->over = true; webkit_web_view_terminate_web_process(p->view); }
}

typedef struct { uint32_t turn; void (*then)(Shot *, Page *, const char *); } Question;
static void answers(Object *view, Object *result, void *data) {
    Question q = *(Question *)data;
    free(data);
    Error *e = NULL;
    Object *v = webkit_web_view_call_async_javascript_function_finish(view, result, &e);
    char *text = v ? jsc_value_to_string(v) : NULL;
    Shot *x = waits_for(q.turn);
    Page *p = x ? page_of(x) : NULL;
    if (p) q.then(x, p, text ? text : "");
    g_free(text);
    if (v) g_object_unref(v);
    if (e) g_error_free(e);
}

static void ask(Shot *x, Page *p, int phase, const char *script, void (*then)(Shot *, Page *, const char *)) {
    Question *q = malloc(sizeof *q);
    if (!q) return;
    x->phase = phase; x->turn = ++turns;
    *q = (Question){ x->turn, then };
    void *values = g_variant_new_parsed("{'v': <%s>, 'g': <%s>}", x->color, p->dark ? "#000" : "#fff");
    webkit_web_view_call_async_javascript_function(p->view, script, -1, values, WF_WORLD, NULL, NULL, answers, q);
}

// To look at a large page takes long, and all other pages wait for that. So the longer it takes, the longer is the pause.
static uint64_t look_takes;
static void rest(Shot *x) {
    enum { MOST = 1000 };
    uint64_t pause = 0;
    for (Shot *s = shots; s; s = s->next) pause += s->done ? 0 : 2 * look_takes;
    x->phase = RESTS; x->again = wf_now() + EVERY + (pause < MOST ? pause : MOST);
}

static void color_came(Shot *x, Page *p, const char *all) {
    int c[3] = { 255, 255, 255 }, i = 0;
    char *own = strdup(all), *next = NULL;
    for (char *line = own ? strtok_r(own, "\n", &next) : NULL; line; line = strtok_r(NULL, "\n", &next), i++) if (i < 3) c[i] = atoi(line); else wf_missing(p, line);
    free(own);
    x->ground = (Rgba){ c[0] / 255.0, c[1] / 255.0, c[2] / 255.0, 1 };
    x->phase = PAINTS;
    x->again = wf_now() + EVERY;
    x->until = wf_now() + DRAWS;
}

static void take(Shot *x, Page *p, int why) {
    x->why = why;
    x->until = wf_now() + ANSWERS;
    // An empty page has told no height: it gets the whole place now.
    if (!p->sized && x->high > 0) wf_stand(p, p->w, (int)x->high, p->dots, true);
    ask(x, p, LAST, LAST_JS, color_came);
}

static void time_is_up(Shot *x, Page *p) {
    wf_tell_open(p);
    take(x, p, !x->loaded ? TIME_UP : p->loads ? WAITING : x->restless ? x->restless : TIME_UP);
}

static uint64_t print_of(void *surface, int w, int h) {
    uint64_t sum = 14695981039346656037u;
    const uint8_t *from = cairo_image_surface_get_data(surface);
    int stride = cairo_image_surface_get_stride(surface);
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) sum = (sum ^ ((const uint32_t *)(const void *)(from + (size_t)y * (size_t)stride))[x]) * 1099511628211u;
    return ((sum ^ (uint64_t)w) * 1099511628211u ^ (uint64_t)h) * 1099511628211u;
}

static uint64_t look_at(Page *p) {
    uint64_t from = wf_now();
    void *surface = wf_whole(p, (Rgba){ 1, 1, 1, 1 });
    uint64_t look = surface ? print_of(surface, p->w, p->h) : 0;
    if (surface) cairo_surface_destroy(surface);
    look_takes = wf_now() - from;
    return look;
}

// A page that has painted nothing new looks the same, so it is not compared.
static void rests(Shot *x, Page *p, const char *now) {
    uint64_t t = wf_now(), look = x->look;
    x->loaded = *now == '1' || *now == '2';
    if (!x->loaded) { rest(x); return; }
    if (!x->first) x->first = t;
    bool moves = *now == '1';
    if (!moves && (!x->looked || x->frames != p->frames)) { x->frames = p->frames; look = look_at(p); }
    bool other = moves || (x->looked && x->look != look), asks = p->loads || x->traffic != p->traffic;
    // The app may be busy and still owe it the size for its height.
    bool waits = p->for_picture && p->measured != p->heights;
    if (!x->looked || other || asks || waits) {
        x->same_since = t; x->same = 0; x->traffic = p->traffic;
        // Too early to tell: it may just be taking its size.
        x->restless = other && t - x->first >= STILL ? IS_MOVING : asks ? WAITING : TIME_UP;
    }
    if (!moves) { x->look = look; x->looked = true; }
    x->same++;
    if (x->same >= LOOKS && t - x->same_since >= STILL) take(x, p, READY); else rest(x);
}

// The PNG takes long to pack, and the widgets beside it must go on.
typedef struct { void *surface; uint8_t *png; size_t len, room; void (*then)(void *, const uint8_t *, size_t); void *data; } Pack;
static int more(void *data, const uint8_t *bytes, unsigned count) {
    enum { GOOD = 0, NO_MEMORY = 1 };
    Pack *k = data;
    if (k->len + count > k->room) {
        size_t room = (k->len + count) * 2;
        uint8_t *png = realloc(k->png, room);
        if (!png) return NO_MEMORY;
        k->png = png; k->room = room;
    }
    memcpy(k->png + k->len, bytes, count);
    k->len += count;
    return GOOD;
}
static int packed(void *data) {
    Pack *k = data;
    k->then(k->data, k->len ? k->png : NULL, k->len);
    free(k->png); free(k);
    return 0;
}
static void *pack(void *data) {
    Pack *k = data;
    if (cairo_surface_write_to_png_stream(k->surface, more, k)) k->len = 0;
    cairo_surface_destroy(k->surface);
    g_timeout_add(0, packed, k);
    return NULL;
}
void wf_pack(void *surface, void (*then)(void *, const uint8_t *, size_t), void *data) {
    Pack *k = surface ? calloc(1, sizeof *k) : NULL;
    pthread_t t;
    if (k) *k = (Pack){ .surface = surface, .then = then, .data = data };
    if (k && !pthread_create(&t, NULL, pack, k)) { pthread_detach(t); return; }
    if (surface) cairo_surface_destroy(surface);
    free(k);
    then(data, NULL, 0);
}
static void drawn(void *turn, const uint8_t *png, size_t len) { Shot *x = waits_for((uint32_t)(uintptr_t)turn); if (x) finish(x, png ? x->why : NO_ANSWER, png, len); }
static void draw(Shot *x, Page *p) {
    x->phase = PACKED; x->turn = ++turns;
    wf_pack(wf_whole(p, x->ground), drawn, (void *)(uintptr_t)x->turn);
}

static void step(Shot *x, Page *p, uint64_t now) {
    if (x->phase == BEGINS) {
        if (!p->began) { if (now >= x->until) finish(x, NO_ANSWER, NULL, 0); return; }
        if (x->within <= 0) { take(x, p, NOW); return; }
        x->until = now + (uint64_t)(x->within * 1000);
        x->phase = RESTS; x->again = 0;
    }
    if (now >= x->until) { if (x->phase < LAST) time_is_up(x, p); else finish(x, NO_ANSWER, NULL, 0); return; }
    if (now < x->again) return;
    if (x->phase == PAINTS) draw(x, p);
    else if (x->phase == RESTS) { if (p->ready) ask(x, p, ASKED, REST_JS, rests); else rest(x); }
}

static int tick(void *data) {
    (void)data;
    for (Shot *x = shots; x; x = x->next) {
        Page *p = x->done ? NULL : page_of(x);
        if (p) step(x, p, wf_now()); else x->done = true;
    }
    for (Shot **at = &shots; *at;) {
        Shot *x = *at;
        if (!x->done) { at = &x->next; continue; }
        *at = x->next;
        Page *p = page_of(x);
        if (p && !--p->shots) wf_stand(p, p->w, p->h, p->dots, p->near);
        free(x->color); free(x);
    }
    return ticks = shots != NULL;
}

void wf_shoot(Page *p, double within, double high, const char *color) {
    // Before all that pages say: one that talks without end must not take away the time of the others.
    enum { FIRST_OF_ALL = -100 };
    Shot *x = calloc(1, sizeof *x), **at = &shots;
    if (!x) return;
    if (within <= 0 && !p->ready) { within = LOADS; wf_follow_loads(p); }
    *x = (Shot){ .within = within, .high = high, .color = strdup(color), .until = wf_now() + STARTS };
    strcpy(x->page, p->secret);
    if (!x->color) { free(x); return; }
    while (*at) at = &(*at)->next;
    *at = x;
    p->shots++;
    wf_stand(p, p->w, p->h, p->dots, p->near);
    if (!ticks) ticks = g_timeout_add_full(FIRST_OF_ALL, TICK, tick, NULL, NULL) > 0;
}
