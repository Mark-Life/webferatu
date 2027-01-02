// Where a panel goes, and what it tells of that.
#define _GNU_SOURCE
#include "panel.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

// As long as WebKit itself takes what follows for the work of a click.
enum { CLICK = 5000 };

static bool starts(const char *s, const char *with) { return !strncasecmp(s, with, strlen(with)); }
static void set(char **at, const char *to) { char *new = to ? strdup(to) : NULL; free(*at); *at = new; }

char *wf_site(const char *a) {
    const char *from = strstr(a, "://");
    if (!from || from == a || strcspn(a, "/?#:") != (size_t)(from - a)) return strdup("");
    from += 3;
    size_t scheme = (size_t)(from - a), len = strcspn(from, "/?#");
    for (size_t i = 0; i < len; i++) if (from[i] == '@') { from += i + 1; len -= i + 1; i = 0; }
    char *out = len ? malloc(scheme + len + 1) : NULL;
    if (!out) return strdup("");
    memcpy(out, a, scheme); memcpy(out + scheme, from, len); out[scheme + len] = 0;
    return out;
}

static bool for_pages(const char *a) {
    static const char *const ALL[] = { "http://", "https://", "about:", "data:", "blob:" };
    for (size_t i = 0; i < sizeof ALL / sizeof *ALL; i++) if (starts(a, ALL[i])) return true;
    return false;
}
// What a person typed can hold what is in no address.
static bool is_address(const char *a) {
    size_t name = strcspn(a, ":");
    if (!for_pages(a)) return false;
    if (!starts(a, "http")) return true;
    const char *host = a + name + 3;
    size_t len = strcspn(host, "/?#");
    if (!len) return false;
    for (size_t i = 0; i < len; i++) if ((unsigned char)host[i] <= ' ' || strchr("<>\\^`{|}\"", host[i])) return false;
    return true;
}

// How often a load that WebKit cut off by itself is tried again.
enum { TRIES = 5 };
static int trouble_of(const Error *e) {
    const char *of = g_quark_to_string(e->domain);
    if (!strcmp(of, "g-resolver-error-quark")) { enum { FOR_NOW = 1 }; return e->code == FOR_NOW ? OFFLINE : NO_NAME; }
    if (!strcmp(of, "g-tls-error-quark")) return BAD_CERTIFICATE;
    if (!strcmp(of, "WebKitPolicyError")) return e->code == 101 ? BAD_ADDRESS : e->code == 102 ? NO_PAGE : OTHER;
    if (!strcmp(of, "WebKitNetworkError") && e->code == 302) return HALTED;
    if (!strcmp(of, "g-io-error-quark")) switch (e->code) {
        case 24: return TOO_LATE;
        case 28: return NO_NAME;
        case 38: return OFFLINE;
        case 34: case 37: case 39: case 44: return NO_SERVER;
    }
    // The server took the line and then put it down.
    if (!strcmp(of, "soup-session-error-quark") || !strcmp(of, "g-socket-client-error-quark")) return NO_SERVER;
    return OTHER;
}

void *wf_here(Page *p) { return webkit_back_forward_list_get_current_item(webkit_web_view_get_back_forward_list(p->view)); }
bool wf_loads_now(Page *p) { Panel *q = p->panel; return (q->doubted || webkit_web_view_is_loading(p->view)) && !q->stays; }

// WebKit names the address that is coming before its page is there. Only one that the app asked for may stand over the page of another.
const char *wf_address(Page *p) {
    Panel *q = p->panel;
    if (q->lost) return q->lost;
    if (wf_loads_now(p) && q->coming && q->own == q->load) return q->coming;
    void *item = wf_here(p);
    const char *at = !item ? NULL : webkit_web_view_is_loading(p->view) ? webkit_back_forward_list_item_get_uri(item) : webkit_web_view_get_uri(p->view);
    return at ? at : q->child ? "about:blank" : "";
}

bool wf_is_hidden(Page *p) { return p->panel && (p->panel->trouble || p->panel->ended); }

// Hidden for the page too, as nobody can see it.
static void show(Page *p) {
    Panel *q = p->panel;
    wf_stand(p, p->w, p->h, p->dots, p->near);
    if (wf_is_hidden(p) || !q->veiled) return;
    q->veiled = false; q->shows = true;
    p->dirty = (Box){ 0, 0, p->w, p->h };
    gtk_widget_queue_draw(p->view);
}
static void hide(Page *p) {
    Panel *q = p->panel;
    wf_no_list(p);
    if (!q->veiled || q->shows) wf_say(p, SHOWN, 0, 0, 0, 0, NULL);
    q->veiled = true; q->shows = false;
    wf_stand(p, p->w, p->h, p->dots, p->near);
}
void wf_first_seen(Page *p) { if (p->panel->shows) { p->panel->shows = false; wf_say(p, SHOWN, 1, 0, 0, 0, NULL); } }

static void clear(Page *p) { Panel *q = p->panel; q->trouble = 0; set(&q->lost, NULL); set(&q->why, NULL); wf_changed(p); }

static int tell(void *data) {
    Page *p = wf_page((uint32_t)(uintptr_t)data);
    if (!p || !p->panel) return 0;
    Panel *q = p->panel;
    q->soon = false;
    if (!wf_loads_now(p)) set(&q->coming, NULL);
    if (q->jump && q->jump == q->load && q->jump != q->begun && !webkit_web_view_is_loading(p->view) && !q->ended) { clear(p); q->soon = true; q->jump = 0; q->quiet = false; show(p); q->soon = false; }
    bool back = webkit_web_view_can_go_back(p->view) || (q->trouble && wf_here(p));
    unsigned can = (wf_loads_now(p) ? 1u : 0) | (back ? 2u : 0) | (webkit_web_view_can_go_forward(p->view) ? 4u : 0);
    const char *title = wf_is_hidden(p) ? NULL : webkit_web_view_get_title(p->view);
    char *text = NULL, *all = NULL;
    if (asprintf(&text, "%s\n%s\n%s", wf_address(p), title ? title : "", q->why ? q->why : "") < 0) return 0;
    // A title is one line.
    char *from = strchr(text, '\n') + 1, *end = text + strlen(text) - (q->why ? strlen(q->why) : 0) - 1;
    for (char *c = from; c < end; c++) if (*c == '\n') *c = ' ';
    if (asprintf(&all, "%u %d %s", can, q->trouble, text) < 0) { free(text); return 0; }
    if (!q->told || strcmp(all, q->told)) { wf_say(p, PAGE_NOW, can, q->trouble, 0, 0, text); free(q->told); q->told = all; } else free(all);
    free(text);
    return 0;
}
// Several of these come in one turn.
void wf_changed(Page *p) { if (!p->panel->soon) { p->panel->soon = true; g_timeout_add(0, tell, (void *)(uintptr_t)p->n); } }
static void changed(Object *view, void *what, Page *p) { (void)view; (void)what; wf_changed(p); }

static void page_began(Page *p) {
    p->panel->quiet = false;
    wf_unask(p, ALERT, FILES);
    wf_unask(p, SIGN_IN, WHERE);
}

// The page before would stand under an address that is not its own.
void wf_fails(Page *p, int trouble, const char *address, const char *why) {
    Panel *q = p->panel;
    wf_agent(p, "fails", 0, 0, 0);
    char *at = strdup(address ? address : "");
    q->trouble = trouble; set(&q->lost, at); set(&q->why, why);
    free(at);
    q->led = q->doubted = false; q->jump = 0;
    page_began(p);
    hide(p);
    wf_ready(p);
    wf_changed(p);
}

static void load(Page *p, const char *address) {
    Panel *q = p->panel;
    char *to = strdup(address);
    if (!is_address(to)) { webkit_web_view_stop_loading(p->view); q->begun = q->load; wf_fails(p, BAD_ADDRESS, to, NULL); free(to); return; }
    clear(p);
    set(&q->wanted, to); set(&q->coming, to);
    q->own = q->sent = ++q->load;
    webkit_web_view_load_uri(p->view, to);
    free(to);
}

static int look(void *data) { Page *p = wf_page((uint32_t)(uintptr_t)data); if (p && p->panel) wf_changed(p); return 0; }

void wf_go(Page *p, int how, const char *to) {
    enum { SOON = 100 };
    Panel *q = p->panel;
    q->spent = true; q->halt = false; q->tries = how == HALT ? TRIES : 0;
    wf_goes_away(p, how == HALT);
    q->doubted = false;
    if (how != HALT) q->stays = false;
    if (how != HALT && p->hung) { q->later = true; q->later_how = how; set(&q->later_to, to); webkit_web_view_terminate_web_process(p->view); return; }
    if (how != HALT) wf_renew(p);
    uint32_t before = q->load;
    void *item = wf_here(p);
    if (how != HALT) { q->led = true; set(&q->coming, NULL); }
    // Stopped before it has begun, a load would count as loading for ever. So that waits for its begin.
    if (how == HALT) { q->halt = wf_loads_now(p) && q->load != q->begun; if (!q->halt) webkit_web_view_stop_loading(p->view); return; }
    if (how == LOAD) load(p, to);
    else if (how == RELOAD && q->lost) load(p, q->lost);
    else if (how == RELOAD && !item) { q->led = false; return; }
    // The page that failed is not in the list of WebKit: the one before it is still there.
    else if (how == BACK && q->trouble && item) {
        clear(p);
        if (!q->ended) { show(p); q->led = false; return; }
        q->own = ++q->load;
        webkit_web_view_go_to_back_forward_list_item(p->view, item);
    } else {
        bool can = how == RELOAD || (how == BACK ? webkit_web_view_can_go_back(p->view) : webkit_web_view_can_go_forward(p->view));
        if (!can) { q->led = false; return; }
        q->own = ++q->load;
        if (how == RELOAD) webkit_web_view_reload(p->view); else if (how == BACK) webkit_web_view_go_back(p->view); else webkit_web_view_go_forward(p->view);
    }
    if (q->load == before) { q->led = false; return; }
    q->jump = q->trouble || q->quiet || how == LOAD ? q->load : 0;
    if (q->jump) g_timeout_add(SOON, look, (void *)(uintptr_t)p->n);
}

bool wf_by_person(Page *p) { return !p->panel->spent && p->touched && wf_now() - p->touched < CLICK; }

static void not_opened(Page *p, const char *what, const char *address) {
    char all[2100];
    snprintf(all, sizeof all, "webferatu: %s: %.2000s", what, address);
    wf_line(p, "warn", all);
}
static void link_or_line(Page *p, const char *address) {
    if (wf_by_person(p)) { p->panel->spent = true; wf_say(p, LINK, 0, 0, 0, 0, address); } else not_opened(p, "not opened", address);
}

static bool is_file(Object *decision) {
    Object *response = webkit_response_policy_decision_get_response(decision);
    void *all = webkit_uri_response_get_http_headers(response);
    const char *how = all ? soup_message_headers_get_one(all, "Content-Disposition") : NULL;
    while (how && *how == ' ') how++;
    return !webkit_response_policy_decision_is_mime_type_supported(decision) || (how && starts(how, "attachment"));
}

static int decides(Object *view, Object *decision, int kind, Page *p) {
    enum { MOVES, NEW_WINDOW, RESPONSE, A_LINK = 0 };
    (void)view;
    Panel *q = p->panel;
    if (kind == RESPONSE) {
        if (!is_file(decision)) webkit_policy_decision_use(decision);
        else if (wf_takes_file(p)) webkit_policy_decision_download(decision);
        else webkit_policy_decision_ignore(decision);
        return 1;
    }
    // What the page may do with it is looked at in `opens`.
    if (kind == NEW_WINDOW) { webkit_policy_decision_use(decision); return 1; }
    Object *action = webkit_navigation_policy_decision_get_navigation_action(decision);
    const char *to = webkit_uri_request_get_uri(webkit_navigation_action_get_request(action));
    if (!to) to = "";
    // The page that is hidden behind a trouble may not come back by itself.
    bool alone = q->trouble && !q->led, page = for_pages(to) && !q->gone && !alone;
    if (webkit_navigation_action_get_navigation_type(action) == A_LINK && p->touched > q->refuses && wf_now() - p->touched < CLICK) wf_listens_again(p);
    if (page) { q->goes = wf_now(); webkit_policy_decision_use(decision); return 1; }
    webkit_policy_decision_ignore(decision);
    if (!alone) link_or_line(p, to);
    return 1;
}

static void loads(Object *view, int event, Page *p) {
    enum { STARTED, REDIRECTED, COMMITTED, FINISHED };
    Panel *q = p->panel;
    // Older versions say nothing of a port that is not for pages, and load an empty page in its place.
    const char *now = event == COMMITTED ? webkit_web_view_get_uri(view) : NULL;
    bool put_in = now && q->wanted && q->sent == q->load && !strcmp(now, "about:blank") && !starts(q->wanted, "about:");
    if (event == STARTED) {
        if (q->load == q->begun) q->load++;
        q->begun = q->load; q->stays = false; q->goes = 0;
        if (q->halt) { q->halt = false; webkit_web_view_stop_loading(view); }
    }
    if (event == COMMITTED) {
        q->ended = q->led = false; q->jump = 0; set(&q->coming, NULL);
        p->asked = 0;
        wf_forget_loads(p); p->missing_count = 0;
        wf_say(p, BEGAN, 0, 0, 0, 0, NULL);
        wf_agent(p, "began", 0, 0, 0);
        page_began(p);
        // An empty page belongs to the one that made it, and that can be a frame of another site, also in a new window.
        free(q->site);
        q->site = now && !starts(now, "about:") ? wf_site(starts(now, "blob:") ? now + 5 : now) : NULL;
        clear(p);
        if (put_in) wf_fails(p, OTHER, q->wanted, "Not allowed to use restricted network port"); else show(p);
    }
    if (event == COMMITTED && (!q->store->net || wf_net_lost(q->store->net))) wf_find_nets();
    if (event == COMMITTED && !p->ready) wf_when_read(p);
    if (event == FINISHED && !p->ready) wf_ready(p);
    wf_changed(p);
}

static int fails(Object *view, int event, const char *address, Error *e, Page *p) {
    (void)view;
    enum { STARTED, REDIRECTED, COMMITTED };
    Panel *q = p->panel;
    int trouble = trouble_of(e);
    // One that a newer one has ended. A page that is there stays when what follows is cut off.
    bool old = q->load != q->begun && (trouble == HALTED || !q->wanted || !address || strcmp(address, q->wanted));
    if (event == COMMITTED || old) { wf_changed(p); return 1; }
    // After a no to a certificate, WebKit can cut off the next try by itself, before it looks at the certificate.
    enum { CUT_OFF = 19 };
    bool cut = event == STARTED && e->code == CUT_OFF && !strcmp(g_quark_to_string(e->domain), "g-io-error-quark");
    if (cut && q->wanted && q->sent == q->load && q->tries < TRIES) { q->tries++; load(p, q->wanted); return 1; }
    q->begun = q->load; q->quiet = false;
    wf_unask(p, SIGN_IN, CERTIFICATE);
    // Where a page is, a load that was stopped or became a file changes nothing.
    bool stays = wf_here(p) && !q->trouble && !q->ended;
    if ((trouble == HALTED || trouble == NO_PAGE) && stays) { q->led = false; set(&q->coming, NULL); wf_changed(p); return 1; }
    wf_fails(p, trouble, address ? address : q->wanted, trouble == OTHER ? e->message : NULL);
    return 1;
}

static void process_ended(Object *view, int why, Page *p) {
    (void)view; (void)why;
    Panel *q = p->panel;
    p->asked = 0; p->hung = false;
    q->ended = true;
    wf_agent(p, "ends", 1, 0, 0);
    hide(p);
    if (q->later) { q->later = false; char *to = q->later_to; q->later_to = NULL; wf_go(p, q->later_how, to ? to : ""); free(to); return; }
    page_began(p);
    // First that no page is there: else one who hears of the end still finds its title.
    tell((void *)(uintptr_t)p->n);
    wf_say(p, STOPPED, CRASHED, 0, 0, 0, NULL);
    wf_ready(p);
    wf_changed(p);
}

// A page gets one new window for a click, as a blocker of popups allows. The two can talk, so they have the same store.
static Object *opens(Object *view, Object *action, Page *p) {
    (void)view;
    const char *to = webkit_uri_request_get_uri(webkit_navigation_action_get_request(action));
    if (!to) to = "";
    if (!wf_by_person(p)) { not_opened(p, "no new window without a click", to); return NULL; }
    p->panel->spent = true;
    if (*to && !for_pages(to)) { wf_say(p, LINK, 0, 0, 0, 0, to); return NULL; }
    static uint32_t count;
    enum { OF_PAGES = 1u << 31 };
    Page *c = wf_new_page(OF_PAGES + ++count);
    if (!c || !(c->panel = calloc(1, sizeof *c->panel))) return NULL;
    Panel *q = c->panel;
    q->store = wf_same_store(p->panel->store); q->browser = strdup(p->panel->browser); q->child = true; q->veiled = true; q->spent = true;
    wf_say_bytes(c, OPENED, p->n, 0, 0, 0, NULL, 0);
    wf_agent(c, "opens", 0, 0, 0);
    wf_build(c, p->view);
    // The page that opened it can write into it at once.
    c->ready = true;
    show(c);
    return c->view;
}
static void closed(Object *view, Page *p) { (void)view; wf_say(p, CLOSED, 0, 0, 0, 0, NULL); }

// It sends again what the page did not want, to the window around it.
static int key_left(Object *window, Key *e, Page *p) {
    enum { MOST = 64, ESCAPE = 27, FUNCTION_KEYS = 0xf704, LAST_OF_THEM = 0xf70f, UI_COMMAND = 1 | 4 | 8 };
    (void)window;
    Panel *q = p->panel;
    if (e->type == EV_KEY_DOWN && q->agent_key && e->time == q->agent_key) { wf_agent(p, "unused", 0, 0, 0); return 0; }
    for (unsigned i = 0; i < MOST; i++) {
        if (!q->given[i].time || q->given[i].time != e->time) continue;
        double a = q->given[i].a, c = q->given[i].c;
        q->given[i].time = 0;
        if (e->type == EV_KEY_DOWN && a && (a == ESCAPE || ((uint32_t)c & UI_COMMAND) || (a >= FUNCTION_KEYS && a <= LAST_OF_THEM))) wf_say(p, LEFT, a, q->given[i].b, c, 0, NULL);
    }
    // WebKit waits for it to come back once more.
    return 0;
}

static int refused(void) { return 1; }
static int no_menu(Object *view) { Page *p = wf_page_of(view); if (p) wf_agent(p, "shut", 0, 0, 0); return 1; }
static int no_color(Object *view, Object *request, Page *p) { (void)view; wf_agent(p, "shut", 0, 0, 0); webkit_color_chooser_request_cancel(request); wf_line(p, "warn", "webferatu: there is no list of colors here"); return 1; }

void wf_hear_panel(Page *p) {
    Object *v = p->view;
    ON(v, "decide-policy", decides, p);
    ON(v, "load-changed", loads, p);
    ON(v, "load-failed", fails, p);
    ON(v, "web-process-terminated", process_ended, p);
    ON(v, "create", opens, p);
    ON(v, "close", closed, p);
    ON(v, "run-color-chooser", no_color, p);
    static const char *const TELLS[] = { "notify::uri", "notify::title", "notify::is-loading" };
    for (size_t i = 0; i < sizeof TELLS / sizeof *TELLS; i++) ON(v, TELLS[i], changed, p);
    ON(p->window, "key-press-event", key_left, p);
    static const char *const NEVER[] = { "print", "enter-fullscreen", "show-notification" };
    for (size_t i = 0; i < sizeof NEVER / sizeof *NEVER; i++) ON(v, NEVER[i], refused, p);
    ON(v, "context-menu", no_menu, p);
    wf_hear_questions(p);
    wf_follow_loads(p);
    wf_hear_finds(p);
}

void wf_browse(Page *p, const char *store, const char *browser, const char *address) {
    char why[3400] = "there is no memory", line[3500];
    Panel *q = p->panel = calloc(1, sizeof *p->panel);
    if (q) { q->veiled = true; q->browser = strdup(browser); q->store = wf_store(store, why, sizeof why); }
    if (!q || !q->store) {
        snprintf(line, sizeof line, "webferatu: no panel, as %s", why);
        wf_line(p, "error", line);
        wf_say(p, STOPPED, NO_ENGINE, 0, 0, 0, NULL);
        p->dead = true;
        return;
    }
    wf_agent(p, "opens", 0, 0, 0);
    wf_build(p, NULL);
    // A page can load before it has a place.
    wf_stand(p, 800, 600, 1, false);
    if (*address) load(p, address);
}

// After `forget` a page goes on in the new store, with the places where it was.
void wf_renew(Page *p) {
    Panel *q = p->panel;
    Store *next = wf_newer(q->store);
    if (next == q->store) return;
    void *was = webkit_web_view_get_session_state(p->view);
    int w = p->w, h = p->h; double dots = p->dots;
    bool keys = p->keys;
    wf_take_down(p);
    wf_leave_store(q->store);
    q->store = wf_same_store(next);
    p->w = p->h = 0; p->dots = 0; p->shown = p->inside = p->keys = false;
    wf_build(p, NULL);
    webkit_web_view_restore_session_state(p->view, was);
    webkit_web_view_session_state_unref(was);
    wf_stand(p, w, h, dots, p->near);
    if (keys) wf_keys(p, true);
}

bool wf_can_answer(Page *p) {
    if (wf_is_hidden(p)) return false;
    for (Page *o = wf_pages(); o; o = o->next) if (o->panel && o->manager == p->manager && wf_stands_still(o)) return false;
    return true;
}

void wf_closes(Page *p) {
    Panel *q = p->panel;
    q->gone = q->spent = true;
    wf_ends_asking(p);
    wf_end_files(p);
}
void wf_free_panel(Page *p) {
    Panel *q = p->panel;
    if (!q) return;
    wf_agent(p, "closes", 0, 0, 0);
    wf_listens_again(p);
    wf_leave_store(q->store);
    free(q->browser); free(q->lost); free(q->why); free(q->coming); free(q->wanted); free(q->told); free(q->later_to); free(q->site);
    free(q);
    p->panel = NULL;
}
