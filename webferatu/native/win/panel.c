// One panel: a browser page that goes where the person leads it.
#include "panel.h"
#include <stdio.h>
#include <stdlib.h>

static const IID COMPLETED_2 = { 0xfdf8b738, 0xee1e, 0x4db2, { 0xa3, 0x29, 0x8d, 0x7d, 0x7b, 0x74, 0xd7, 0x92 } };

// As long as Chromium itself takes what follows for the work of a click.
enum { CLICK = 5000 };
// Blood counts its pages from 1 on. Those that a page opens are counted from here.
static uint32_t opened = 0x40000000;

static void set(wchar_t **to, wchar_t *taken) { free(*to); *to = taken; }

bool wf_for_pages(const wchar_t *a) {
    static const wchar_t *const ALL[] = { L"http:", L"https:", L"about:", L"data:", L"blob:" };
    for (size_t i = 0; i < sizeof ALL / sizeof *ALL; i++) if (!_wcsnicmp(a, ALL[i], wcslen(ALL[i]))) return true;
    return false;
}

bool wf_by_person(Slot *s, BOOL person) {
    Panel *p = s->panel;
    ULONGLONG now = GetTickCount64();
    return person && (s->clicked > p->spent || now - p->spent > CLICK);
}

static bool has(Slot *s, int place) { BOOL yes = FALSE; if (s->view) CALL(s->view, place, (void *, BOOL *), &yes); return yes; }

static wchar_t *address_of(Slot *s) {
    Panel *p = s->panel;
    if (p->lost) return wf_copy(p->lost);
    if (p->loading && p->coming) return wf_copy(p->coming);
    return wf_copy(p->here ? p->here : p->child ? L"about:blank" : L"");
}

// Chromium calls a page without a title by its address.
static wchar_t *title_of(Slot *s) {
    wchar_t *title = s->panel->trouble || !s->panel->alive ? wf_copy(L"") : wf_take(s->view, VIEW_TITLE), *at = wf_copy(s->panel->here);
    size_t len = title ? wcslen(title) : 0;
    wchar_t *after = at && len ? wcsstr(at, title) : NULL;
    if (after && (after == at || (after > at + 1 && after[-1] == '/' && after[-2] == '/'))) *title = 0;
    for (wchar_t *c = title; c && *c; c++) if (*c == '\n' || *c == '\r') *c = ' ';
    free(at);
    return title;
}

static void show(Slot *s) {
    Panel *p = s->panel;
    s->veiled = !p->alive || p->trouble;
    wf_stand(s);
    wf_commit(s->in);
    if (s->veiled) wf_stop_pointing(s);
    if (s->veiled && s->in->keys == s->life) wf_let_go(s);
    if (p->shown == !s->veiled) return;
    p->shown = !s->veiled;
    wf_note(s, SHOWN, p->shown, 0, 0, 0, NULL);
}

// Tells the app what is new.
void wf_changed(Slot *s) {
    Panel *p = s->panel;
    if (p->clears) return;
    bool back = has(s, VIEW_CAN_BACK) || (p->trouble && p->alive);
    uint32_t can = (p->loading ? 1 : 0) | (back ? 2 : 0) | (has(s, VIEW_CAN_FORWARD) ? 4 : 0);
    wchar_t *address = address_of(s), *title = title_of(s), code[40], why[80] = L"";
    if (p->trouble == OTHER && p->cause) swprintf(why, 80, L"WebView2 says: %.50ls", p->cause);
    else if (p->trouble == OTHER) swprintf(why, 80, L"WebView2 says: error %d", p->why);
    swprintf(code, 40, L"%u %d ", can, p->trouble);
    wchar_t *text = address && title ? wf_join(address, L"\n", title, L"\n", why, NULL) : NULL, *all = text ? wf_join(code, text, NULL) : NULL;
    char *now = all ? wf_narrow(all) : NULL, *words = text ? wf_narrow(text) : NULL;
    if (now && words && (!p->told || strcmp(now, p->told))) { free(p->told); p->told = now; now = NULL; wf_note(s, PAGE_NOW, can, p->trouble, 0, 0, words); }
    free(now); free(words); free(all); free(text); free(title); free(address);
}

static void fails(Slot *s, int trouble, int why, const wchar_t *address) {
    Panel *p = s->panel;
    p->trouble = trouble; p->why = why; p->led = false; p->loading = false;
    set(&p->lost, wf_copy(address));
    set(&p->coming, NULL);
    wf_page_began(s);
    show(s);
    wf_changed(s);
}

static void clear(Slot *s) { s->panel->trouble = 0; set(&s->panel->lost, NULL); }

static void load(Slot *s, const wchar_t *address) {
    Panel *p = s->panel;
    wchar_t *to = wf_copy(address);
    set(&p->wanted, to);
    if (!to) return;
    clear(s);
    bool good = wf_for_pages(to);
    if (good) { p->loading = true; set(&p->coming, wf_copy(to)); good = SUCCEEDED(CALL(s->view, VIEW_NAVIGATE, (void *, const wchar_t *), to)); p->expects += good; if (good) wf_waits(s); }
    else CALL(s->view, VIEW_STOP, (void *));
    if (!good) { fails(s, BAD_ADDRESS, 0, to); return; }
    wf_changed(s);
}

static void go(Slot *s, int how, const wchar_t *to);

static void go_after(Slot *s) {
    Panel *p = s->panel;
    int how = p->next_how;
    wchar_t *to = p->next_to;
    p->next_how = NOT_NOW; p->next_to = NULL;
    go(s, how, to ? to : L"");
    free(to);
}

static void go(Slot *s, int how, const wchar_t *to) {
    Panel *p = s->panel;
    if (!p->open) {
        // Its browser process has ended, and with it what was before this page: a new one begins where the person was.
        const wchar_t *last = how == LOAD ? to : p->lost ? p->lost : p->coming ? p->coming : p->here;
        if (how != HALT && last) set(&p->wanted, wf_copy(last));
        if (how != HALT && !s->asked_for) { wf_waits(s); wf_environment(s); }
        return;
    }
    p->spent = GetTickCount64(); p->halt = false;
    wf_goes_away(s, how == HALT);
    // In the same process nothing else would begin.
    if (s->hung && how != HALT) {
        wf_waits(s);
        p->next_how = how;
        set(&p->next_to, wf_copy(to));
        wf_tool(s, L"", L"Page.crash", L"{}", NULL, 0);
        return;
    }
    if (how != HALT) p->led = true;
    if (how == BACK || how == FORWARD) set(&p->coming, NULL);
    switch (how) {
        case LOAD: load(s, to); return;
        case HALT:
            if (p->expects && p->loading) p->halt = true; else CALL(s->view, VIEW_STOP, (void *));
            return;
        case RELOAD:
            if ((p->lost && !p->failing) || (p->loading && p->coming)) { wchar_t *again = wf_copy(p->lost ? p->lost : p->coming); load(s, again ? again : L""); free(again); return; }
            p->loading = true; p->expects++;
            wf_waits(s);
            if (p->lost) set(&p->coming, wf_copy(p->lost));
            clear(s);
            CALL(s->view, VIEW_RELOAD, (void *));
            break;
        case BACK:
            // The page that an address of the app has hidden is still there.
            if (p->trouble && p->alive) { clear(s); show(s); break; }
            if (has(s, VIEW_CAN_BACK)) { clear(s); wf_waits(s); CALL(s->view, VIEW_BACK, (void *)); }
            break;
        default:
            if (has(s, VIEW_CAN_FORWARD)) { clear(s); wf_waits(s); CALL(s->view, VIEW_FORWARD, (void *)); }
    }
    wf_changed(s);
}

// The page was asked to go, and the person stays.
void wf_stays(Slot *s) {
    Panel *p = s->panel;
    p->loading = false; p->expects = 0;
    set(&p->coming, NULL);
    wf_changed(s);
}

static void run_later(Slot *s);

static void starts(Slot *s, void *sender, void *args, uint32_t data) {
    enum { REDIRECTED = 5, NUMBER = 9 };
    (void)sender; (void)data;
    Panel *p = s->panel;
    BOOL person = FALSE, redirected = FALSE;
    uint64_t number = 0;
    wchar_t *to = wf_take(args, NAVIGATION_ADDRESS);
    CALL(args, NAVIGATION_BY_PERSON, (void *, BOOL *), &person);
    CALL(args, REDIRECTED, (void *, BOOL *), &redirected);
    CALL(args, NUMBER, (void *, uint64_t *), &number);
    bool page = to && wf_for_pages(to);
    // A page that is hidden behind a trouble may not come back by itself. The page of an error tries that, also before its load has ended.
    bool itself = !p->expects && !p->led && (p->trouble || (p->failing && p->loading));
    if (!page || itself) {
        CALL(args, NAVIGATION_CANCEL, (void *, BOOL), TRUE);
        if (!page && to) wf_leads_out(s, to, person);
        free(to);
        return;
    }
    if (!p->expects && !redirected) {
        set(&p->coming, NULL);
        if (wf_by_person(s, person)) wf_listens_again(s);
    }
    // The request is out already, and only a stop ends it.
    if (p->halt) { CALL(args, NAVIGATION_CANCEL, (void *, BOOL), TRUE); CALL(s->view, VIEW_STOP, (void *)); }
    if (p->expects) p->expects--;
    if (!p->expects) p->waits = 0;
    p->halt = p->failing = p->file_came = p->distrusted = false;
    p->now = number; p->loading = p->leaving = true; s->asked = 0;
    set(&p->cause, NULL);
    set(&p->at, to);
    wf_changed(s);
}

static void comes(Slot *s, void *sender, void *args, uint32_t data) {
    enum { IS_ERROR = 3, NUMBER = 4 };
    (void)sender; (void)data;
    Panel *p = s->panel;
    BOOL error = FALSE;
    uint64_t number = 0;
    CALL(args, IS_ERROR, (void *, BOOL *), &error);
    CALL(args, NUMBER, (void *, uint64_t *), &number);
    if (!p->open || number != p->now) return;
    p->alive = !error; p->failing = error; p->leaving = false;
    if (error) { show(s); return; }
    set(&p->coming, NULL);
    set(&p->here, wf_take(s->view, VIEW_SOURCE));
    p->first = p->looks + 1;
    wf_forget_search(s);
    wf_forget_missing(s);
    wf_know_page(s);
    wf_hands_next_page(s);
    wf_note(s, BEGAN, 0, 0, 0, 0, NULL);
    wf_page_began(s);
    clear(s);
    show(s);
    wf_changed(s);
}

// WebView2 has no status for most of them.
static int trouble_of(const wchar_t *cause, int status) {
    static const struct { const wchar_t *name; int trouble; } ALL[] = {
        { L"ERR_NAME_", NO_NAME }, { L"ERR_INTERNET_DISCONNECTED", OFFLINE }, { L"ERR_NETWORK_", OFFLINE }, { L"ERR_CONNECTION_TIMED_OUT", TIME_UP }, { L"ERR_TIMED_OUT", TIME_UP },
        { L"ERR_CONNECTION_", NO_SERVER }, { L"ERR_ADDRESS_", NO_SERVER }, { L"ERR_EMPTY_RESPONSE", NO_SERVER }, { L"ERR_CERT_", BAD_CERTIFICATE }, { L"ERR_ABORTED", HALTED },
    };
    for (size_t i = 0; cause && i < sizeof ALL / sizeof *ALL; i++) if (wcsstr(cause, ALL[i].name)) return ALL[i].trouble;
    enum { UNREACHABLE = 6, TOO_LONG, ABORTED = 9, RESET, DISCONNECTED, NO_CONNECTION, NO_SUCH_NAME, CANCELED };
    if (status >= 1 && status <= 5) return BAD_CERTIFICATE;
    switch (status) {
        case UNREACHABLE: case ABORTED: case RESET: case NO_CONNECTION: return NO_SERVER;
        case TOO_LONG: return TIME_UP;
        case DISCONNECTED: return OFFLINE;
        case NO_SUCH_NAME: return NO_NAME;
        case CANCELED: return HALTED;
    }
    return OTHER;
}

static void ends(Slot *s, void *sender, void *args, uint32_t data) {
    enum { GOOD = 3, STATUS, NUMBER, HTTP };
    (void)sender; (void)data;
    Panel *p = s->panel;
    BOOL good = FALSE;
    int status = 0, http = 0;
    uint64_t number = 0;
    void *more = NULL;
    CALL(args, GOOD, (void *, BOOL *), &good);
    CALL(args, STATUS, (void *, int *), &status);
    CALL(args, NUMBER, (void *, uint64_t *), &number);
    QUERY(args, &COMPLETED_2, &more);
    if (more) CALL(more, HTTP, (void *, int *), &http);
    RELEASE(more);
    if (number != p->now) return;
    // Another load of the app has ended this one.
    if (!good && !p->failing && p->expects) return;
    p->loading = p->leaving = false; p->expects = 0;
    if (!good && p->failing && http) { p->alive = true; p->failing = false; show(s); }
    else if (!good && p->failing) fails(s, p->distrusted ? BAD_CERTIFICATE : trouble_of(p->cause, status), status, p->at);
    else if (!good && p->distrusted) fails(s, BAD_CERTIFICATE, status, p->at);
    else if (!good && !p->alive) fails(s, p->file_came ? NO_PAGE : trouble_of(p->cause, status), status, p->at);
    else if (!good) { p->quiet = false; set(&p->coming, NULL); wf_load_failed(s); }
    run_later(s);
    wf_changed(s);
}

static void has_document(Slot *s, void *sender, void *args, uint32_t data) { (void)sender; (void)args; (void)data; if (s->panel->alive) run_later(s); }
static void differs(Slot *s, void *sender, void *args, uint32_t data) { (void)sender; (void)args; (void)data; wf_changed(s); }

// A jump inside a page, and a way back to one, is no load.
static void moved(Slot *s, void *sender, void *args, uint32_t data) {
    (void)sender; (void)data;
    BOOL other = TRUE;
    // It can be late, and of the page before.
    if (!s->panel->expects) s->panel->waits = 0;
    CALL(args, 3, (void *, BOOL *), &other);
    if (!other && s->panel->expects) { s->panel->expects = s->panel->waits = 0; s->panel->loading = false; set(&s->panel->coming, NULL); }
    if (!other) { s->panel->quiet = false; set(&s->panel->here, wf_take(s->view, VIEW_SOURCE)); }
    wf_changed(s);
}

// An address that is not for a page.
void wf_leads_out(Slot *s, const wchar_t *to, BOOL person) {
    char *a = wf_narrow(to), line[2100];
    if (wf_by_person(s, person)) { s->panel->spent = GetTickCount64(); wf_note(s, LINK, 0, 0, 0, 0, a); }
    else { snprintf(line, sizeof line, "webferatu: not opened: %.2000s", a ? a : ""); wf_line(s, "warn", line); }
    free(a);
}

static void leads_out(Slot *s, void *sender, void *args, uint32_t data) {
    enum { ADDRESS = 3, BY_PERSON = 5, CANCEL = 7 };
    (void)sender; (void)data;
    BOOL person = FALSE;
    wchar_t *to = wf_take(args, ADDRESS);
    CALL(args, BY_PERSON, (void *, BOOL *), &person);
    CALL(args, CANCEL, (void *, BOOL), TRUE);
    if (to) wf_leads_out(s, to, person);
    free(to);
}

static void closes(Slot *s, void *sender, void *args, uint32_t data) { (void)sender; (void)args; (void)data; wf_note(s, CLOSED, 0, 0, 0, 0, NULL); }

static void let_open(Panel *p, void *view) {
    if (!p->opener.args) return;
    if (view) CALL(p->opener.args, WINDOW_NEW, (void *, void *), view);
    CALL(p->opener.args, WINDOW_HANDLED, (void *, BOOL), TRUE);
    CALL(p->opener.wait, DEFERRAL_COMPLETE, (void *));
    RELEASE(p->opener.wait);
    RELEASE(p->opener.args);
}

// A page gets one new window for a click, as a blocker of popups allows. It has the same store, or the two could not talk.
static void wants_window(Slot *s, void *sender, void *args, uint32_t data) {
    (void)sender; (void)data;
    BOOL person = FALSE;
    wchar_t *to = wf_take(args, WINDOW_ADDRESS);
    CALL(args, WINDOW_BY_PERSON, (void *, BOOL *), &person);
    CALL(args, WINDOW_HANDLED, (void *, BOOL), TRUE);
    bool page = to && (!*to || wf_for_pages(to));
    if (!page || !wf_by_person(s, person)) { if (to) wf_leads_out(s, to, person); free(to); return; }
    s->panel->spent = GetTickCount64();
    Slot *c = wf_new_slot(s->in, opened++, PANELS);
    Panel *p = c ? c->panel : NULL;
    free(to);
    if (!p) return;
    wcscpy(p->profile, s->panel->profile);
    p->memory = s->panel->memory; p->child = true;
    if (s->panel->browser) p->browser = wf_copy(s->panel->browser);
    CALL(args, 1, (void *));
    p->opener.args = args;
    CALL(args, WINDOW_WAIT, (void *, void **), &p->opener.wait);
    wf_note(c, OPENED, s->n, 0, 0, 0, NULL);
    wf_waits(c);
    wf_environment(c);
}

static void closed(Slot *s) { wf_end_controller(s); wf_forget_frames(s); wf_forget_loads(s); s->panel->open = s->asked_for = s->ready = false; }

static void broke(Slot *s, void *sender, void *args, uint32_t data) {
    enum { BROWSER, PAGE_PROCESS, SILENT };
    (void)sender; (void)data;
    Panel *p = s->panel;
    int kind = -1;
    CALL(args, FAILED_KIND, (void *, int *), &kind);
    if (kind == SILENT && !wf_stands_still(s)) wf_hangs(s);
    if (kind != BROWSER && kind != PAGE_PROCESS) return;
    if (kind == BROWSER) { wf_environment_gone(s->kind); wf_browser_ended(s); wf_files_break(s); closed(s); }
    s->asked = 0; s->hung = false;
    if (p->next_how != NOT_NOW) { p->alive = false; go_after(s); return; }
    wf_panel_stopped(s, CRASHED);
}

bool wf_goes(Slot *s) { return s->panel->leaving; }

void wf_panel_stopped(Slot *s, int why) {
    Panel *p = s->panel;
    p->waits = 0;
    let_open(p, NULL);
    if (p->clears) { wf_empty_store(s); return; }
    wf_ends_acting(s);
    wf_hands_next_page(s);
    p->alive = p->loading = p->leaving = false; p->expects = 0;
    wf_page_began(s);
    show(s);
    wf_note(s, STOPPED, why, 0, 0, 0, NULL);
}

void wf_panel_gives_up(Slot *s) {
    wf_environment_silent(s);
    closed(s);
    wf_panel_stopped(s, CRASHED);
}

// The first page can begin.
static void begins(Slot *s, void *result, void *json, uint32_t data) {
    (void)result; (void)json; (void)data;
    Panel *p = s->panel;
    if (p->open) return;
    wf_environment_opened();
    p->open = true; p->sent_back = p->waits = 0;
    if (p->clears) { wf_empty_store(s); return; }
    let_open(p, s->view);
    if (p->wanted && *p->wanted) { wchar_t *to = wf_copy(p->wanted); load(s, to ? to : L""); free(to); return; }
    else { p->alive = true; show(s); run_later(s); }
    wf_changed(s);
}

bool wf_panel_turns(Slot *s, HRESULT r) {
    // A browser that is ending still refuses, and then goes. WebView2 itself takes other arguments only some 100 ms after it was asked with the first.
    enum { WITH_THE_RIGHT_ONES = 3, TRIES = 8 };
    Panel *p = s->panel;
    if (r != HRESULT_FROM_WIN32(ERROR_INVALID_STATE)) return false;
    if (++p->sent_back > TRIES) { p->sent_back = 0; wf_environment_opened(); return false; }
    if (p->sent_back == WITH_THE_RIGHT_ONES + 1) wf_environment_other(s);
    else { s->asked_for = false; wf_panel_later(s); }
    return true;
}

void wf_panel_made(Slot *s) {
    const RECT at_first = { 0, 0, 800, 600 };
    wf_know_process(s);
    CALL(s->controller, CONTROLLER_OWN_SCALE, (void *, BOOL), FALSE);
    if (!s->bounds.right) CALL(s->controller, CONTROLLER_BOUNDS, (void *, RECT), at_first);
    const struct { int place; WhenCalled f; } all[] = {
        { VIEW_ON_NAVIGATION, starts }, { VIEW_ON_CONTENT, comes }, { VIEW_ON_END, ends }, { VIEW_ON_DOCUMENT, has_document }, { VIEW_ON_SOURCE, moved }, { VIEW_ON_HISTORY, differs }, { VIEW_ON_TITLE, differs },
        { VIEW_ON_WINDOW, wants_window }, { VIEW_ON_CLOSE, closes }, { VIEW_ON_FAILED, broke }, { VIEW_ON_SCHEME, leads_out }, { VIEW_ON_DOWNLOAD, wf_download },
    };
    for (size_t i = 0; i < sizeof all / sizeof *all; i++) wf_listen(s->view, all[i].place, s->life, all[i].f);
    wf_manners(s);
    wf_listen_asks(s);
    wf_hear_page(s);
    wf_set_up_tools(s, begins);
    show(s);
}

static void ran(Slot *s, void *result, void *json, uint32_t ticket) {
    const wchar_t *all = json;
    bool came = SUCCEEDED((HRESULT)(intptr_t)result) && all;
    wchar_t *value = came ? wf_string(wf_member(wf_member(all, L"result"), L"value")) : NULL;
    char *text = value && !wf_member(all, L"exceptionDetails") ? wf_narrow(value) : NULL;
    if (text && *text) wf_note(s, ANSWER, ticket, *text == '1', 0, 0, text + 1);
    else wf_note(s, ANSWER, ticket, 0, 0, 0, came ? "the script could not be read" : "the page went away before the answer");
    free(text);
    free(value);
}

static void run_later(Slot *s) {
    s->ready = true;
    while (s->waiting) {
        Script *x = s->waiting;
        s->waiting = x->next;
        void *w = wf_when(s->life, ran, x->ticket);
        wf_ask(s, x->text, true, w);
        RELEASE(w);
        free(x->text);
        free(x);
    }
}

void wf_panel_run(Slot *s, const uint8_t *script, size_t len, uint32_t ticket) {
    wchar_t *body = wf_wide((const char *)script, len);
    wchar_t *all = body ? wf_join(L"(async()=>{", body, L"\n})().then(v=>{const s=JSON.stringify(v===undefined?null:v);return s===undefined?'0the answer is no JSON':'1'+s},e=>'0'+String(e))", NULL) : NULL;
    Script *x = all ? calloc(1, sizeof *x) : NULL, **at = &s->waiting;
    free(body);
    if (!x) { free(all); return; }
    *x = (Script){ NULL, all, ticket };
    s->owed++;
    while (*at) at = &(*at)->next;
    *at = x;
    if (s->ready) run_later(s);
}

// True when nobody else has its store in memory.
bool wf_panel_ends(Slot *s) {
    Panel *p = s->panel;
    bool last = p->memory;
    for (Slot *o = wf_slots(); o; o = o->next) if (o != s && o->panel && !wcscmp(o->panel->profile, p->profile)) last = false;
    let_open(p, NULL);
    wf_ends_asking(s);
    wf_stop_files(s);
    wf_forget_choosers(s);
    wf_forget_frames(s);
    wf_forget_search(s);
    return last;
}

Panel *wf_new_panel(void) {
    Panel *p = calloc(1, sizeof *p);
    if (p) p->next_how = NOT_NOW;
    return p;
}

void wf_free_panel(Panel *p) {
    if (!p) return;
    free(p->browser); free(p->wanted); free(p->coming); free(p->lost); free(p->at); free(p->here); free(p->cause); free(p->told); free(p->next_to); free(p->login);
    free(p);
}

uint32_t webferatu_browse(uint64_t window, uint32_t n, const uint8_t *store, size_t store_len, const uint8_t *browser, size_t browser_len, const uint8_t *address, size_t len) {
    Window *w = wf_runtime() ? wf_window_of(window) : NULL;
    Slot *s = w ? wf_new_slot(w, n, PANELS) : NULL;
    if (!s) return 0;
    wf_name_profile(s->panel, (const char *)store, store_len);
    if (browser_len) s->panel->browser = wf_wide((const char *)browser, browser_len);
    s->panel->wanted = wf_wide((const char *)address, len);
    wf_waits(s);
    wf_environment(s);
    return 1;
}

void webferatu_go(uint64_t window, uint32_t n, uint32_t how, const uint8_t *address, size_t len) {
    Slot *s = wf_find(window, n);
    wchar_t *to = s && s->panel ? wf_wide((const char *)address, len) : NULL;
    if (to) go(s, (int)how, to);
    free(to);
}
