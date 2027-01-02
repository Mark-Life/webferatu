// One widget: its page, what it tells, and where it may go.
#define _GNU_SOURCE
#include "panel.h"
#include "../scripts.h"
#include <math.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/random.h>
#include <sys/wait.h>

enum { ALL_FRAMES, TOP_FRAME };
enum { AT_START = 0 };

// In all frames: who was clicked, and what the pointer looks like. In the first: where it would go.
static const char HEARS[] =
    "{const tell=webkit.messageHandlers.used,top_=window===top;{const webkit={messageHandlers:{used:{postMessage:()=>tell.postMessage(top_?'top':'frame')}}};" WF_USED_JS "}"
    "if(top_)window.navigation?.addEventListener('navigate',e=>{if(e.cancelable&&!e.destination.sameDocument){e.preventDefault();tell.postMessage((e.downloadRequest==null?'goes:':'loads:')+e.destination.url.slice(0,8192))}})}";

// WebKit asks a program of the session for cameras, and waits for it without end.
#define NO_CAMERA_JS "try{Object.defineProperty(MediaDevices.prototype,'getUserMedia',{value:()=>Promise.reject(new DOMException('A widget has no camera and no microphone','NotAllowedError')),writable:false,configurable:false})}catch{}"

static bool starts(const char *s, const char *with) { return !strncasecmp(s, with, strlen(with)); }

void wf_stop_for(Page *p, int why, const char *line) {
    if (p->dead) return;
    // Its process ends after this, and that tells the rest.
    if (p->panel) { if (line) wf_say(p, LINE, 0, 0, 0, 0, line); return; }
    p->dead = true;
    if (p->view) gtk_widget_hide(p->view);
    wf_say(p, STOPPED, why, 0, 0, 0, line);
}
void wf_stop(Page *p, int why) { wf_stop_for(p, why, NULL); }

static void used(Page *p) {
    p->active = wf_now();
    if (p->used) return;
    p->used = true;
    wf_say(p, TOUCHED, 0, 0, 0, 0, NULL);
}

static void line_with(Page *p, const char *before, const char *address) {
    char all[2100];
    snprintf(all, sizeof all, "%s%.2000s", before, address);
    wf_line(p, "warn", all);
}

// For WebKit a script of ours is a click too. So we look when a person did one, and if it was in the page or in a frame.
static void link_to(Page *p, const char *address) {
    enum { LONG_AGO = 1000 };
    uint64_t now = wf_now();
    bool person = now - p->touched < LONG_AGO && now - p->clicked < LONG_AGO;
    bool plain = (starts(address, "http://") || starts(address, "https://") || starts(address, "mailto:")) && !starts(address, WF_ADDRESS);
    // One for each click.
    if (person && plain) { p->clicked = 0; wf_say(p, LINK, 0, 0, 0, 0, address); }
    else line_with(p, "webferatu: not opened: ", address);
}

static char *text_of(void *result) { return jsc_value_to_string(webkit_javascript_result_get_js_value(result)); }

static void run_waiting(Page *p);

static void hears_size(Object *m, void *result, Page *p) {
    (void)m;
    char *t = text_of(result);
    double high = 0, wide = 0;
    p->active = wf_now();
    if (!strcmp(t, "ready")) { p->ready = true; run_waiting(p); }
    else if (sscanf(t, "%lf,%lf", &high, &wide) == 2) {
        // A page has no height while its scripts still load.
        if (high > 0) p->sized = true;
        wf_say(p, HEIGHT, high, wide, ++p->heights, 0, NULL);
    }
    g_free(t);
}

static void hears_use(Object *m, void *result, Page *p) {
    (void)m;
    char *t = text_of(result);
    if (starts(t, "cursor:")) wf_say(p, CURSOR, atoi(t + 7), 0, 0, 0, NULL);
    else if (starts(t, "pick:")) wf_picked(p, atoi(t + 5));
    else if (p->panel) {}
    else if (starts(t, "goes:")) link_to(p, t + 5);
    else if (starts(t, "loads:")) wf_line(p, "warn", "webferatu: downloads are not possible");
    else { used(p); if (!strcmp(t, "top")) p->clicked = p->active; }
    g_free(t);
}

static void hears_page(Object *m, void *result, Page *p) {
    (void)m;
    // With its length: a text can have a zero in it.
    size_t len = 0;
    void *bytes = jsc_value_to_string_as_bytes(webkit_javascript_result_get_js_value(result));
    const char *from = g_bytes_get_data(bytes, &len);
    bool own = len > 32 && !strncmp(from, p->secret, 32);
    char *t = own ? strndup(from + 32, len - 32) : NULL, *s = t;
    g_bytes_unref(bytes);
    p->active = wf_now();
    double sent = t ? strtod(t, &s) : 0;
    if (!wf_hears(p, len, sent) || !t) { free(t); return; }
    s += *s == ' ';
    // From a panel the address of the page stands before it, as two can share this line.
    char *rest = p->panel ? strchr(s, '\n') : NULL;
    if (rest) { *rest = 0; p = wf_speaker(p, s); s = rest + 1; }
    if (p->panel && !(starts(s, "log:") || starts(s, "info:") || starts(s, "warn:") || starts(s, "error:") || starts(s, "debug:"))) *s = 0;
    if (starts(s, "message:")) wf_say(p, MESSAGE, 0, 0, 0, 0, s + 8);
    else if (starts(s, "saved:")) wf_say(p, SAVED, 0, 0, 0, 0, s + 6);
    else if (starts(s, "unsaved:")) { wf_say(p, UNSAVED, 0, 0, 0, 0, NULL); wf_line(p, "error", s + 8); }
    else if (starts(s, "error:not loaded: ")) wf_missing(p, s + 18);
    else if (starts(s, "log:") || starts(s, "info:") || starts(s, "warn:") || starts(s, "error:") || starts(s, "debug:")) wf_say(p, LINE, 0, 0, 0, 0, s);
    free(t);
}

// The windows that a page opens have its manager, so what comes there is of one of them.
static void hears_family(Object *m, void *result, void *data) { (void)data; for (Page *p = wf_pages(); p; p = p->next) if (p->manager == m) { hears_page(m, result, p); return; } }
static void family_uses(Object *m, void *result, void *data) {
    (void)data;
    char *t = text_of(result);
    bool pick = starts(t, "pick:");
    g_free(t);
    for (Page *p = wf_pages(); p; p = p->next) if (p->manager == m && (pick ? p->menu != NULL : p->inside)) { hears_use(m, result, p); return; }
}

// The page loads once. What the page itself would open is stopped in it before: see HEARS. What comes here is for a frame, or went around that.
static int decides(Object *view, Object *decision, int kind, Page *p) {
    enum { GO, NEW_WINDOW, RESPONSE };
    (void)view;
    if (kind == RESPONSE) {
        bool page = webkit_response_policy_decision_is_main_frame_main_resource(decision);
        bool good = page ? !p->loaded : webkit_response_policy_decision_is_mime_type_supported(decision);
        if (good) webkit_policy_decision_use(decision); else webkit_policy_decision_ignore(decision);
        return 1;
    }
    enum { A_LINK = 0 };
    Object *action = webkit_navigation_policy_decision_get_navigation_action(decision);
    const char *address = webkit_uri_request_get_uri(webkit_navigation_action_get_request(action));
    if (!address) address = "";
    if (kind == GO && !p->began) { p->began = true; webkit_policy_decision_use(decision); return 1; }
    if (kind == GO && wf_may_reach(p, address)) { webkit_policy_decision_use(decision); return 1; }
    webkit_policy_decision_ignore(decision);
    if (kind == NEW_WINDOW || webkit_navigation_action_get_navigation_type(action) == A_LINK) link_to(p, address); else line_with(p, "webferatu: no frame for: ", address);
    return 1;
}

static void loads(Object *view, int event, Page *p) {
    enum { STARTED, REDIRECTED, COMMITTED, FINISHED };
    if (event == COMMITTED && !p->loaded) { p->loaded = true; return; }
    if (!p->loaded || event == FINISHED) return;
    if (event == COMMITTED) { wf_stop(p, UNGUARDED); return; }
    webkit_web_view_stop_loading(view);
    line_with(p, "webferatu: not opened: ", webkit_web_view_get_uri(view));
}

static void ended(Object *view, int why, Page *p) { (void)view; (void)why; wf_stop(p, CRASHED); }

// What would be a window of the system. Each of these is an answer: "done".
static int refused(void) { return 1; }
static int no_permission(Object *view, Object *request, void *p) { (void)view; (void)p; webkit_permission_request_deny(request); return 1; }
static int no_file(Object *view, Object *request, Page *p) { (void)view; webkit_file_chooser_request_cancel(request); wf_line(p, "warn", "webferatu: a widget cannot open files"); return 1; }
static int no_login(Object *view, Object *request, void *p) { (void)view; (void)p; webkit_authentication_request_cancel(request); return 1; }
static int no_color(Object *view, Object *request, Page *p) { (void)view; webkit_color_chooser_request_cancel(request); wf_line(p, "warn", "webferatu: there is no list of colors here"); return 1; }
static void no_download(Object *context, Object *download, void *data) { (void)context; (void)data; Page *p = wf_page_of(webkit_download_get_web_view(download)); webkit_download_cancel(download); if (p) wf_line(p, "warn", "webferatu: downloads are not possible"); }

// WebKit puts each page into a closed room of `bwrap`, which it takes from this path, and ends the program if that fails. Some systems forbid such rooms.
bool wf_rooms(void) {
    static int known;
    if (known) return known > 0;
    known = -1;
    pid_t child; int how = 1;
    char *const args[] = { "/usr/bin/bwrap", "--ro-bind", "/", "/", "--unshare-all", "--proc", "/proc", "--dev", "/dev", "true", NULL };
    if (!posix_spawn(&child, args[0], NULL, NULL, args, environ) && waitpid(child, &how, 0) == child && !how) known = 1;
    return known > 0;
}

void wf_add_script(Page *p, const char *text, int frames, const char *world) {
    void *s = world ? webkit_user_script_new_for_world(text, frames, AT_START, world, NULL, NULL) : webkit_user_script_new(text, frames, AT_START, NULL, NULL);
    webkit_user_content_manager_add_script(p->manager, s);
    webkit_user_script_unref(s);
}

// A page can send long texts here too, and things that have no text.
static int hears_turn(Object *m, Object *value, void *reply, void *data) {
    (void)data;
    if (jsc_value_is_number(value)) { webkit_script_message_reply_return_value(reply, value); return 1; }
    char *t = jsc_value_to_string(value);
    for (Page *p = wf_pages(); p; p = p->next) if (p->manager == m) { wf_hears(p, t ? strlen(t) : 0, 0); break; }
    g_free(t);
    return 0;
}

bool wf_hear_scripts(Page *p) {
    uint8_t noise[16];
    if (getrandom(noise, sizeof noise, 0) != sizeof noise) return false;
    for (int i = 0; i < 16; i++) snprintf(p->secret + 2 * i, 3, "%02x", noise[i]);
    Object *m = p->manager;
    ON(m, "script-message-received::webferatu", p->panel ? hears_family : hears_page, p->panel ? NULL : p);
    ON(m, "script-message-received::used", p->panel ? family_uses : hears_use, p->panel ? NULL : p);
    if (!p->panel) ON(m, "script-message-received::size", hears_size, p);
    ON(m, "script-message-with-reply-received::webferatuTurn", hears_turn, NULL);
    if (!webkit_user_content_manager_register_script_message_handler(m, "webferatu")) return false;
    if (!webkit_user_content_manager_register_script_message_handler_with_reply(m, "webferatuTurn", NULL)) return false;
    if (!webkit_user_content_manager_register_script_message_handler_in_world(m, "size", WF_WORLD)) return false;
    if (!webkit_user_content_manager_register_script_message_handler_in_world(m, "used", WF_WORLD)) return false;
    return true;
}

static bool listens(Page *p) {
    if (!wf_hear_scripts(p)) return false;
    char own[sizeof WF_PAGE_JS + sizeof WF_TURN_JS + 300];
    snprintf(own, sizeof own, "{const port=window.webkit.messageHandlers.webferatu,raw=port.postMessage.bind(port),now=Date.now,secret='%s',webkit={messageHandlers:{webferatu:{postMessage:s=>raw(secret+now()+' '+s)}}}," WF_TURN_JS ";%s}", p->secret, WF_PAGE_JS);
    if (!(p->online && p->local)) wf_add_script(p, WF_GUARD_JS, ALL_FRAMES, NULL);
    wf_add_script(p, WF_NO_QUESTIONS_JS NO_CAMERA_JS, ALL_FRAMES, NULL);
    wf_add_script(p, own, TOP_FRAME, NULL);
    wf_add_script(p, WF_SIZE_JS, TOP_FRAME, WF_WORLD);
    wf_add_script(p, HEARS, ALL_FRAMES, WF_WORLD);
    wf_add_script(p, WF_CURSOR_JS, ALL_FRAMES, WF_WORLD);
    return true;
}

static void guarded(Page *p, bool good) {
    if (!good) { wf_stop(p, UNGUARDED); return; }
    webkit_web_view_load_html(p->view, p->html, WF_ADDRESS);
    free(p->html);
    p->html = NULL;
}

// One for all pages, as each has a network process of its own. What a page stores is not shared: its view is ephemeral, and has a store in memory for itself.
static Object *context(void) {
    enum { NO_CACHE = 0 };
    static Object *one;
    if (one) return one;
    char folder[4096];
    snprintf(folder, sizeof folder, "%s/webferatu/pages", g_get_user_cache_dir());
    Object *nothing = g_object_new(webkit_website_data_manager_get_type(), "base-data-directory", folder, "base-cache-directory", folder, NULL);
    one = webkit_web_context_new_with_website_data_manager(nothing);
    g_object_unref(nothing);
    webkit_web_context_set_sandbox_enabled(one, wf_rooms());
    webkit_web_context_set_cache_model(one, NO_CACHE);
    ON(one, "download-started", no_download, NULL);
    return one;
}

void wf_open(Page *p) {
    g_object_set(gtk_settings_get_default(), "gtk-application-prefer-dark-theme", (int)p->dark, NULL);
    p->active = wf_now();
    static bool told;
    if (!wf_rooms() && !told) { told = true; wf_line(p, "warn", "webferatu: this system has no bwrap that works, so pages run without the sandbox of WebKit"); }
    p->manager = webkit_user_content_manager_new();
    Object *settings = webkit_settings_new();
    g_object_set(settings, "enable-developer-extras", 0, "enable-back-forward-navigation-gestures", 0, "javascript-can-open-windows-automatically", 0, "enable-fullscreen", 0, "enable-smooth-scrolling", 0, "enable-webrtc", (int)(p->online && p->local), NULL);
    p->view = g_object_new(webkit_web_view_get_type(), "web-context", context(), "is-ephemeral", 1, "user-content-manager", p->manager, "settings", settings, NULL);
    p->window = wf_new_window();
    wf_hold_view(p);
    if (p->for_picture) wf_follow_loads(p);
    ON(p->view, "draw", wf_draws, p);
    ON(p->view, "decide-policy", decides, p);
    ON(p->view, "load-changed", loads, p);
    ON(p->view, "web-process-terminated", ended, p);
    ON(p->view, "permission-request", no_permission, p);
    ON(p->view, "run-file-chooser", no_file, p);
    ON(p->view, "run-color-chooser", no_color, p);
    ON(p->view, "authenticate", no_login, p);
    ON(p->view, "show-option-menu", wf_lists, p);
    static const char *const NEVER[] = { "script-dialog", "print", "context-menu", "enter-fullscreen", "show-notification" };
    for (size_t i = 0; i < sizeof NEVER / sizeof *NEVER; i++) ON(p->view, NEVER[i], refused, p);
    webkit_web_view_set_background_color(p->view, &(Rgba){ 0 });
    if (listens(p)) wf_guard(p, settings, guarded); else wf_stop(p, UNGUARDED);
    g_object_unref(settings);
}

void wf_stand(Page *p, int w, int h, double dots, bool shown) {
    p->near = shown;
    shown = (shown || p->shots) && !wf_is_hidden(p);
    if (w <= 0 && p->shots) { w = 640; h = 480; dots = 1; }
    if (p->dead || w <= 0 || h <= 0 || dots <= 0) return;
    int own = gtk_widget_get_scale_factor(p->view);
    if (dots != p->dots) { p->dots = dots; webkit_web_view_set_zoom_level(p->view, dots / own); }
    if (w != p->w || h != p->h) {
        p->w = w; p->h = h;
        int wide = (w + own - 1) / own, high = (h + own - 1) / own;
        gtk_widget_set_size_request(p->view, wide, high);
        gtk_window_resize(p->window, wide, high);
        gtk_widget_queue_draw(p->view);
    }
    if (shown == p->shown) return;
    p->shown = shown;
    if (shown) { gtk_widget_show_all(p->window); wf_keys(p, p->wants_keys); } else gtk_widget_hide(p->view);
}

static void answers(Object *view, Object *result, void *data) {
    Script *x = data;
    Error *e = NULL;
    Object *v = webkit_web_view_call_async_javascript_function_finish(view, result, &e);
    Page *p = wf_page((uint32_t)x->kind);
    // `text` is the secret of the page that was asked: another one may have the number now.
    if (p && !strcmp(p->secret, x->text) && x->ticket) {
        char *json = v ? jsc_value_is_undefined(v) ? NULL : jsc_value_to_json(v, 0) : NULL;
        if (v && (json || jsc_value_is_undefined(v))) wf_say(p, ANSWER, x->ticket, 1, 0, 0, json ? json : "null");
        else wf_say(p, ANSWER, x->ticket, 0, 0, 0, v ? "the answer is no JSON" : e && e->message ? e->message : "the script failed");
        g_free(json);
    } else if (p && !strcmp(p->secret, x->text)) {
        p->asked = 0;
        if (p->hung) { p->hung = false; wf_say(p, AWAKE, 0, 0, 0, 0, NULL); }
    }
    if (v) g_object_unref(v);
    if (e) g_error_free(e);
    free(x->text); free(x);
}

static void read_all(Object *view, Object *result, void *data) {
    char *secret = data;
    Error *e = NULL;
    Object *v = webkit_web_view_call_async_javascript_function_finish(view, result, &e);
    Page *p = wf_page_of(view);
    if (v && p && !p->ready && !strcmp(p->secret, secret)) wf_ready(p);
    if (v) g_object_unref(v);
    if (e) g_error_free(e);
    free(secret);
}
void wf_when_read(Page *p) { webkit_web_view_call_async_javascript_function(p->view, "if(document.readyState==='loading')await new Promise(r=>addEventListener('DOMContentLoaded',r,{once:true}));return 1", -1, NULL, WF_WORLD, NULL, NULL, read_all, strdup(p->secret)); }

// With a ticket, the page's answer is told. `asks`: only that it answers.
static void call(Page *p, const char *script, const char *with, const char *world, uint32_t ticket, bool asks) {
    Script *x = ticket || asks ? calloc(1, sizeof *x) : NULL;
    if (x) *x = (Script){ NULL, (int)p->n, ticket, strdup(p->secret) };
    void *values = with ? g_variant_new_parsed("{'v': <%s>}", with) : NULL;
    webkit_web_view_call_async_javascript_function(p->view, script, -1, values, world, NULL, NULL, x ? answers : NULL, x);
}

void wf_ours(Page *p, const char *script, const char *with) { call(p, script, with, WF_WORLD, 0, false); }

static void run_now(Page *p, const Script *x) {
    static const char STYLE_JS[] = "let s=document.getElementById('webferatu-theme');if(!s){s=document.createElement('style');s.id='webferatu-theme';document.head.prepend(s)}s.textContent=v";
    if (x->kind == STYLE) {
        p->dark = x->ticket;
        g_object_set(gtk_settings_get_default(), "gtk-application-prefer-dark-theme", (int)x->ticket, NULL);
        wf_ours(p, STYLE_JS, x->text);
    } else if (x->kind == TELL) call(p, "try{webferatu.onmessage?.(JSON.parse(v))}catch(e){console.error(e)}", x->text, NULL, 0, false);
    else call(p, x->text, NULL, NULL, x->ticket, false);
}

void wf_ready(Page *p) { p->ready = true; run_waiting(p); }
static void run_waiting(Page *p) {
    while (p->waiting) { Script *x = p->waiting; p->waiting = x->next; run_now(p, x); free(x->text); free(x); }
}

void wf_script(Page *p, int kind, uint32_t ticket, const char *text) {
    Script now = { NULL, kind, ticket, (char *)text };
    p->active = wf_now();
    if (p->ready) { run_now(p, &now); return; }
    Script *x = calloc(1, sizeof *x), **at = &p->waiting;
    if (!x) return;
    *x = now;
    x->text = strdup(text);
    while (*at) at = &(*at)->next;
    *at = x;
}

// Called every 5 seconds. Each question costs processor time, so a page where nothing happened for 30 seconds is asked once a minute.
void wf_watch(Page *p) {
    enum { PATIENCE = 4000, QUIET = 30000, SELDOM = 60000 };
    uint64_t now = wf_now();
    if (!p->ready || p->dead) return;
    if (p->panel && !wf_can_answer(p)) { p->asked = 0; return; }
    if (p->asked) {
        if (now - p->asked < PATIENCE || p->hung) return;
        p->hung = true;
        if (p->panel) wf_agent(p, "ends", 0, 0, 0);
        wf_say(p, STOPPED, HUNG, 0, 0, 0, NULL);
        return;
    }
    if (now - p->active > QUIET && now - p->last_asked < SELDOM) return;
    p->asked = p->last_asked = now;
    call(p, "return 1", NULL, WF_WORLD, 0, true);
}

void wf_end(Page *p) {
    enum { BY_DATA = 16 };
    p->dead = true;
    if (p->panel) { if (p->view) { wf_closes(p); wf_take_down(p); } wf_free_panel(p); wf_no_paint(p); return; }
    wf_no_list(p);
    if (p->view) g_signal_handlers_disconnect_matched(p->view, BY_DATA, 0, 0, NULL, NULL, p);
    if (p->manager) g_signal_handlers_disconnect_matched(p->manager, BY_DATA, 0, 0, NULL, NULL, p);
    // One in an endless loop does not end by itself.
    if (p->view) webkit_web_view_terminate_web_process(p->view);
    if (p->window) gtk_widget_destroy(p->window);
    if (p->manager) g_object_unref(p->manager);
    wf_no_paint(p);
}
