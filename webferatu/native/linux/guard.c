// What a widget may reach. Navigation is in view.c.
#define _GNU_SOURCE
#include "helper.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#define BLOCK(filter) "{\"trigger\":{\"url-filter\":\"" filter "\"},\"action\":{\"type\":\"block\"}}"
#define HOST(name) BLOCK("^[a-z]+://([^/@]*@)?" name "\\\\.?[:/]")

static const char NOTHING[] = "[" BLOCK(".*") "]";
// No server on this computer is asked for the page itself.
static const char NOT_ITSELF[] = "[" HOST("webferatu\\\\.localhost") "]";
static const char NOT_LOCAL[] = "[" HOST("localhost") "," HOST("[^/:]*\\\\.localhost") "," HOST("127\\\\.[0-9.]+") "," HOST("0\\\\.0\\\\.0\\\\.0") "," HOST("\\\\[::1?\\\\]") "," HOST("\\\\[::ffff:7f[0-9a-f:]+\\\\]") "]";

typedef struct { uint32_t n; Page *p; void (*then)(Page *, bool); int kind; } Waits;
static void *made[3];

static void saved(Object *store, Object *result, void *data) {
    Waits w = *(Waits *)data;
    free(data);
    Error *e = NULL;
    void *filter = webkit_user_content_filter_store_save_finish(store, result, &e);
    if (e) g_error_free(e);
    if (filter) made[w.kind] = filter;
    if (!wf_lives(w.p) || w.p->n != w.n) return;
    if (filter) webkit_user_content_manager_add_filter(w.p->manager, filter);
    w.then(w.p, filter != NULL);
}

// WebKit reads the rules from a file.
static Object *store(void) {
    static Object *one;
    if (one) return one;
    char folder[4096];
    snprintf(folder, sizeof folder, "%s/webferatu/rules", g_get_user_cache_dir());
    return one = webkit_user_content_filter_store_new(folder);
}

static void leave_out(Object *settings, bool way_out) {
    static const char *const ASKS[] = { "SpeechRecognitionEnabled", "ScreenCaptureEnabled" };
    // They go around block lists and proxies.
    static const char *const AROUND[] = { "PeerConnectionEnabled", "WebTransportEnabled", "SharedWorkerEnabled" };
    void *all = webkit_settings_get_all_features();
    for (size_t i = 0; all && i < webkit_feature_list_get_length(all); i++) {
        void *f = webkit_feature_list_get(all, i);
        const char *name = webkit_feature_get_identifier(f);
        bool off = false;
        for (int k = 0; k < 2; k++) off = off || !strcmp(name, ASKS[k]);
        for (int k = 0; k < 3 && !way_out; k++) off = off || !strcmp(name, AROUND[k]);
        if (off) webkit_settings_set_feature_enabled(settings, f, 0);
    }
    if (all) webkit_feature_list_unref(all);
}

void wf_guard(Page *p, Object *settings, void (*then)(Page *, bool)) {
    int kind = !p->online ? 0 : p->local ? 1 : 2;
    const char *rules = (const char *[]){ NOTHING, NOT_ITSELF, NOT_LOCAL }[kind];
    leave_out(settings, kind == 1);
    if (!p->online) {
        enum { CUSTOM = 2 };
        // Port 9 of this computer: nothing listens there.
        void *proxy = webkit_network_proxy_settings_new("http://127.0.0.1:9", NULL);
        webkit_website_data_manager_set_network_proxy_settings(webkit_web_context_get_website_data_manager(p->context), CUSTOM, proxy);
        webkit_network_proxy_settings_free(proxy);
    }
    if (made[kind]) { webkit_user_content_manager_add_filter(p->manager, made[kind]); then(p, true); return; }
    Waits *w = malloc(sizeof *w);
    if (!w) { then(p, false); return; }
    *w = (Waits){ p->n, p, then, kind };
    void *bytes = g_bytes_new(rules, strlen(rules));
    webkit_user_content_filter_store_save(store(), (const char *[]){ "nothing", "not-itself", "not-local" }[kind], bytes, NULL, saved, w);
    g_bytes_unref(bytes);
}

static bool starts(const char *s, const char *with) { return !strncasecmp(s, with, strlen(with)); }

// For a frame: the block list does the rest.
bool wf_may_reach(Page *p, const char *a) {
    if (starts(a, "about:") || starts(a, "data:") || starts(a, "blob:")) return true;
    return p->online && (starts(a, "http://") || starts(a, "https://"));
}
