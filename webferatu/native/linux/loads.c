// What a page that nobody sees asks the web for, also in its frames and workers. And what did not come.
// WebKitGTK tells the end of each request, also of one that the page gave up, or that was in a frame that is gone.
#define _GNU_SOURCE
#include "helper.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { MOST_MISSING = 200, LONGEST_MISSING = 2000 };

struct Load { struct Load *next; Object *resource; char *address; uint64_t since; };
struct Text { struct Text *next; char text[]; };

// Not in the middle of a letter.
static char *cut(const char *text) {
    size_t len = strlen(text);
    bool long_one = len > LONGEST_MISSING;
    if (long_one) for (len = LONGEST_MISSING; len && (text[len] & 0xc0) == 0x80;) len--;
    char *out = malloc(len + 4);
    if (out) { memcpy(out, text, len); strcpy(out + len, long_one ? "..." : ""); }
    return out;
}

// A page can say this too, as often and as long as it likes. Each is told once.
void wf_missing(Page *p, const char *what) {
    char *text = p->missing_count < MOST_MISSING ? cut(what) : NULL;
    if (!text) return;
    struct Text **at = &p->missing;
    while (*at && strcmp((*at)->text, text)) at = &(*at)->next;
    size_t size = strlen(text) + 1;
    if (!*at && (*at = calloc(1, sizeof **at + size))) {
        memcpy((*at)->text, text, size);
        p->missing_count++;
        char line[LONGEST_MISSING + 32];
        snprintf(line, sizeof line, "not loaded: %s", text);
        wf_line(p, "error", line);
    }
    free(text);
}

static void drop(Page *p, struct Load **at) {
    enum { BY_DATA = 16 };
    struct Load *x = *at;
    *at = x->next;
    p->traffic++; p->talked_web = wf_now();
    g_signal_handlers_disconnect_matched(x->resource, BY_DATA, 0, 0, NULL, NULL, p);
    g_object_unref(x->resource);
    free(x->address); free(x);
}

static struct Load **find(Page *p, Object *resource) {
    struct Load **at = &p->loads;
    while (*at && (*at)->resource != resource) at = &(*at)->next;
    return at;
}

static void finished(Object *resource, Page *p) {
    struct Load **at = find(p, resource);
    if (!*at) return;
    Object *response = webkit_web_resource_get_response(resource);
    if (response && webkit_uri_response_get_status_code(response) >= 400) wf_missing(p, (*at)->address);
    drop(p, at);
}

static void failed(Object *resource, Error *e, Page *p) {
    enum { CANCELLED = 302 };
    struct Load **at = find(p, resource);
    if (!*at) return;
    if (e->code != CANCELLED) wf_missing(p, (*at)->address);
    drop(p, at);
}

static void not_secure(Object *resource, Object *certificate, int errors, Page *p) {
    (void)certificate; (void)errors;
    struct Load **at = find(p, resource);
    if (*at) { wf_missing(p, (*at)->address); drop(p, at); }
}

static void started(Object *view, Object *resource, Object *request, Page *p) {
    (void)view;
    const char *address = webkit_uri_request_get_uri(request);
    if (!address || (strncmp(address, "http:", 5) && strncmp(address, "https:", 6)) || !strcmp(address, WF_ADDRESS)) return;
    struct Load *x = calloc(1, sizeof *x), **at = &p->loads;
    if (!x) return;
    *x = (struct Load){ *at, g_object_ref(resource), cut(address), wf_now() };
    *at = x;
    p->traffic++; p->talked_web = x->since;
    ON(resource, "finished", finished, p);
    ON(resource, "failed", failed, p);
    ON(resource, "failed-with-tls-errors", not_secure, p);
}

bool wf_waits_for_web(Page *p, uint64_t most) {
    for (struct Load *x = p->loads; x; x = x->next) if (wf_now() - x->since < most) return true;
    return false;
}

void wf_follow_loads(Page *p) {
    if (p->follows) return;
    p->follows = true;
    ON(p->view, "resource-load-started", started, p);
}

// The oldest first.
void wf_tell_open(Page *p) {
    struct Load *all[MOST_MISSING]; int n = 0;
    for (struct Load *x = p->loads; x; x = x->next) all[n++ % MOST_MISSING] = x;
    int from = n > MOST_MISSING ? n - MOST_MISSING : 0;
    while (n-- > from) if (all[n % MOST_MISSING]->address) wf_line(p, "open", all[n % MOST_MISSING]->address);
}

void wf_forget_loads(Page *p) {
    while (p->loads) drop(p, &p->loads);
    while (p->missing) { struct Text *x = p->missing; p->missing = x->next; free(x); }
}
