// What an agent and the person who points need of this system. What they do stands in agent/*.js, in one room of JavaScript that no page can reach.
#define _GNU_SOURCE
#include "panel.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char AGENT[] = {
#embed "agent/base.js"
    , '\n',
#embed "agent/eyes.js"
    , '\n',
#embed "agent/act.js"
    , '\n',
#embed "agent/drag.js"
    , '\n',
#embed "agent/keys.js"
    , 0 };
static const char CALLS[] = "\n(what, ...given) => { const broken = e => host('broken', `${what}: ${e}\\n${e?.stack}`); try { heard[what](...given)?.catch?.(broken); } catch (e) { broken(e); } }";

// As wide as GLib reads them from a call with any number of values.
static const size_t TYPE_NONE = 4, TYPE_DOUBLE = 60, TYPE_STRING = 64;
static Object *room, *agent;

typedef struct { void **all; unsigned len; } Given;
static double number(const Given *g, unsigned i) { return i < g->len ? jsc_value_to_double(g->all[i]) : 0; }
static char *text(const Given *g, unsigned i) { return i < g->len ? jsc_value_to_string(g->all[i]) : NULL; }

static char *state(Page *p) {
    enum { OLD = 3000, GOES = 300 };
    Panel *q = p->panel;
    int family = 0;
    for (Page *o = wf_pages(); o; o = o->next) family += o->manager == p->manager;
    void *item = p->view ? wf_here(p) : NULL;
    const char *address = p->view ? wf_address(p) : "";
    char *site = wf_site(address), *all = NULL;
    bool goes = q->goes && wf_now() - q->goes < GOES, loads = p->view && wf_loads_now(p);
    if (asprintf(&all, "%d %d %d %d %d %d %d %d %d %llu %.4f %.4f %.6f %d\x1f%p\x1f%p\x1f%s\x1f%s", !p->dead, wf_is_hidden(p) || (q->veiled && !item), !p->near, loads, goes, wf_stands_still(p), p->hung, q->asked != NULL, wf_waits_for_web(p, OLD),
        (unsigned long long)(wf_now() - p->talked_web), p->w / p->scale, p->h / p->scale, p->dots / p->scale, family, (void *)p->manager, item, address, site) < 0) all = NULL;
    free(site);
    return all;
}

// A picture of a part of the page goes behind the words, with a zero between.
typedef struct { uint32_t n; char secret[33]; int kind; double a, b, c, d; char *text; } Sight;
static void seen(void *data, const uint8_t *png, size_t len) {
    Sight *x = data;
    Page *p = wf_page(x->n);
    size_t words = strlen(x->text);
    char *all = p && !strcmp(p->secret, x->secret) ? malloc(words + 1 + len) : NULL;
    if (all) {
        memcpy(all, x->text, words + 1);
        if (len) memcpy(all + words + 1, png, len);
        wf_say_bytes(p, (uint32_t)x->kind, x->a, x->b, x->c, x->d, all, words + 1 + len);
    }
    free(all); g_free(x->text); free(x);
}
static void *part_of(Page *p, double x, double y, double w, double h) {
    enum { RGB = 1 };
    double s = p->scale;
    int left = (int)(x * s), top = (int)(y * s), right = (int)((x + w) * s + 0.5), low = (int)((y + h) * s + 0.5);
    if (left < 0) left = 0;
    if (top < 0) top = 0;
    if (right > p->w) right = p->w;
    if (low > p->h) low = p->h;
    void *all = right > left && low > top ? wf_whole(p, (Rgba){ 1, 1, 1, 1 }) : NULL, *part = all ? cairo_image_surface_create(RGB, right - left, low - top) : NULL;
    if (part && !cairo_surface_status(part)) {
        const uint8_t *from = cairo_image_surface_get_data(all); uint8_t *to = cairo_image_surface_get_data(part);
        size_t each = (size_t)cairo_image_surface_get_stride(all), own = (size_t)cairo_image_surface_get_stride(part);
        for (int i = 0; i < low - top; i++) memcpy(to + (size_t)i * own, from + (size_t)(i + top) * each + (size_t)left * 4, (size_t)(right - left) * 4);
        cairo_surface_mark_dirty(part);
    }
    if (all) cairo_surface_destroy(all);
    return part;
}
static void sight(Page *p, const Given *g) {
    Sight *x = calloc(1, sizeof *x);
    if (!x) return;
    *x = (Sight){ .n = p->n, .kind = (int)number(g, 2), .a = number(g, 3), .b = number(g, 4), .c = number(g, 5), .d = number(g, 6), .text = text(g, 7) };
    memcpy(x->secret, p->secret, sizeof x->secret);
    wf_pack(part_of(p, number(g, 8), number(g, 9), number(g, 10), number(g, 11)), seen, x);
}

static void back(double n, const char *with) {
    Object *r = jsc_value_function_call(agent, TYPE_STRING, "back", TYPE_DOUBLE, n, TYPE_STRING, with, TYPE_NONE);
    if (r) g_object_unref(r);
}
static int later(void *data) { back((double)(uintptr_t)data, ""); return 0; }
static void ran(Object *view, Object *result, void *data) {
    Error *e = NULL;
    Object *v = webkit_web_view_call_async_javascript_function_finish(view, result, &e);
    char *json = v && !jsc_value_is_undefined(v) ? jsc_value_to_json(v, 0) : NULL;
    back((double)(uintptr_t)data, json ? json : "null");
    g_free(json);
    if (v) g_object_unref(v);
    if (e) g_error_free(e);
}
static void run(Page *p, const Given *g) {
    char *script = text(g, 4), *with = text(g, 5), *all = NULL;
    void *values = g_variant_new_parsed("{'v': <%s>}", with);
    if (asprintf(&all, "v=JSON.parse(v);%s", script) < 0) all = NULL;
    webkit_web_view_call_async_javascript_function(p->view, all ? all : "", -1, values, number(g, 3) ? NULL : WF_WORLD, NULL, NULL, ran, (void *)(uintptr_t)number(g, 2));
    free(all); g_free(script); g_free(with);
}

static void finds(Page *p, const Given *g) {
    enum { ANY_CASE = 1, BACKWARDS = 8, AROUND = 16, MOST = 1 };
    char *words = text(g, 2);
    Object *f = webkit_web_view_get_find_controller(p->view);
    if (*words) webkit_find_controller_search(f, words, ANY_CASE | AROUND | (number(g, 3) ? BACKWARDS : 0), MOST); else webkit_find_controller_search_finish(f);
    g_free(words);
}
static void found(Object *controller, unsigned count, Page *p) { (void)controller; (void)count; wf_agent(p, "found", 1, 0, 0); }
static void not_found(Object *controller, Page *p) { (void)controller; wf_agent(p, "found", 0, 0, 0); }
void wf_hear_finds(Page *p) {
    Object *f = webkit_web_view_get_find_controller(p->view);
    ON(f, "found-text", found, p);
    ON(f, "failed-to-find-text", not_found, p);
}

static void answers(const Given *g, bool with) {
    char *door = text(g, 1), *task = with ? text(g, 2) : NULL;
    void *reply = NULL;
    sscanf(door, "%p", &reply);
    if (task) { Object *v = jsc_value_new_string(room, task); webkit_script_message_reply_return_value(reply, v); g_object_unref(v); }
    webkit_script_message_reply_unref(reply);
    g_free(door); g_free(task);
}

// Called from the scripts: what, which page, and the rest.
static char *host(Given *g, void *data) {
    (void)data;
    char *what = text(g, 0), *out = NULL;
    Page *p = wf_page((uint32_t)number(g, 1));
    if (p && !p->panel) p = NULL;
    #define IS(name) !strcmp(what, name)
    if (IS("now")) { if (asprintf(&out, "%llu", (unsigned long long)wf_now()) < 0) out = NULL; }
    else if (IS("later")) g_timeout_add((unsigned)number(g, 2), later, (void *)(uintptr_t)number(g, 1));
    else if (IS("answer")) answers(g, true);
    else if (IS("drop")) answers(g, false);
    else if (IS("source")) out = wf_source_script();
    else if (IS("broken")) { char *why = text(g, 1); fprintf(stderr, "webferatu agent: %s\n", why); g_free(why); }
    else if (IS("state")) out = p ? state(p) : strdup("0 1 1 0 0 0 0 0 0 0 0 0 1 0\x1f\x1f\x1f\x1f");
    else if (!p || p->dead || !p->view) { if (IS("run")) back(number(g, 2), "null"); }
    else if (IS("note")) { char *t = text(g, 7); wf_say(p, (uint32_t)number(g, 2), number(g, 3), number(g, 4), number(g, 5), number(g, 6), t); g_free(t); }
    else if (IS("sight")) sight(p, g);
    else if (IS("run")) run(p, g);
    else if (IS("find")) finds(p, g);
    else if (IS("counts")) wf_agent_touches(p);
    else if (IS("mouse")) wf_agent_mouse(p, (int[]){ MOVE, PRESS, RELEASE }[(int)number(g, 2)], number(g, 3), number(g, 4), (uint32_t)number(g, 5), (int)number(g, 6));
    else if (IS("key")) wf_agent_key(p, (uint32_t)number(g, 2), (uint32_t)number(g, 3));
    else if (IS("points")) { p->panel->points = number(g, 2); wf_say(p, POINTS, p->panel->points, 0, 0, 0, NULL); }
    else if (IS("works")) p->panel->works = number(g, 2);
    else if (IS("marks")) { double n[6]; for (unsigned i = 0; i < 6; i++) n[i] = number(g, 3 + i); wf_mark(p, (int)number(g, 2), n); }
    g_free(what);
    return out;
}

static bool begins(void) {
    if (agent) return true;
    room = jsc_context_new();
    Object *f = jsc_value_new_function_variadic(room, "host", (Hook)host, NULL, NULL, TYPE_STRING);
    jsc_context_set_value(room, "host", f);
    g_object_unref(f);
    char *all = malloc(sizeof AGENT + sizeof CALLS);
    if (!all) return false;
    strcpy(all, AGENT); strcat(all, CALLS);
    agent = jsc_context_evaluate(room, all, -1);
    free(all);
    Object *e = jsc_context_get_exception(room);
    if (e) fprintf(stderr, "webferatu agent: %s\n", jsc_exception_get_message(e));
    return agent != NULL;
}

void wf_agent(Page *p, const char *what, double a, double b, double c) {
    if (!begins()) return;
    Object *r = jsc_value_function_call(agent, TYPE_STRING, what, TYPE_DOUBLE, (double)p->n, TYPE_DOUBLE, a, TYPE_DOUBLE, b, TYPE_DOUBLE, c, TYPE_NONE);
    if (r) g_object_unref(r);
}
void wf_agent_tells(const char *what, const char *a, const char *b, const char *c) {
    if (!begins()) return;
    Object *r = jsc_value_function_call(agent, TYPE_STRING, what, TYPE_STRING, a, TYPE_STRING, b, TYPE_STRING, c, TYPE_NONE);
    if (r) g_object_unref(r);
}
void wf_agent_acts(Page *p, const char *all) {
    enum { NUMBERS = 8 };
    double n[NUMBERS] = { 0 };
    char *own = strdup(all), *at = own;
    if (!own || !begins()) { free(own); return; }
    for (int i = 0; i < NUMBERS; i++) n[i] = strtod(at, &at);
    char *on = *at ? at + 1 : at, *text = strchr(on, '\x1f');
    if (text) *text++ = 0;
    Object *r = jsc_value_function_call(agent, TYPE_STRING, "act", TYPE_DOUBLE, (double)p->n, TYPE_DOUBLE, n[0], TYPE_DOUBLE, n[1], TYPE_DOUBLE, n[2], TYPE_DOUBLE, n[3], TYPE_DOUBLE, n[4], TYPE_DOUBLE, n[5], TYPE_DOUBLE, n[6], TYPE_DOUBLE, n[7], TYPE_STRING, on, TYPE_STRING, text ? text : "", TYPE_NONE);
    if (r) g_object_unref(r);
    free(own);
}

bool wf_agent_works(Page *p) { if (!p->panel || !p->panel->works) return false; wf_agent(p, "shut", 0, 0, 0); return true; }

bool wf_agent_hears(Page *p, Head h) {
    enum { ESCAPE = 27, MOVED = 0, DOWN, UP, AWAY, SCROLLED, ENDS };
    if (h.kind == STAND && !h.d) wf_agent(p, "hides", 0, 0, 0);
    // A page has one mouse: a move of the person would lead the drag of the agent elsewhere.
    if (p->panel->dragging && (h.kind == MOVE || h.kind == LEAVE)) return true;
    if (!p->panel->points) { if (h.kind == PRESS || h.kind == TYPE || h.kind == PASTE) wf_agent(p, "person", 0, 0, 0); return false; }
    double own = gtk_widget_get_scale_factor(p->view), x = h.a / p->scale, y = h.b / p->scale;
    switch (h.kind) {
        case MOVE: p->x = h.a / own; p->y = h.b / own; wf_agent(p, "points", MOVED, x, y); return true;
        case PRESS: case RELEASE: if (h.c == 1) wf_agent(p, "points", h.kind == PRESS ? DOWN : UP, x, y); return true;
        case LEAVE: wf_agent(p, "points", AWAY, 0, 0); return true;
        case WHEEL: wf_agent(p, "points", SCROLLED, 0, 0); return false;
        case TYPE: if (h.a == ESCAPE) wf_agent(p, "points", ENDS, 0, 0); return h.a == ESCAPE;
        default: return false;
    }
}
