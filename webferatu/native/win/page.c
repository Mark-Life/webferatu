// One widget: its page, what it tells, and where it may go.
#include "panel.h"
#include <objbase.h>
#include <shlwapi.h>
#include <stdio.h>
#include <stdlib.h>

const IID WF_CONTROLLER_3 = { 0xf9614724, 0x5d2b, 0x41dc, { 0xae, 0xf7, 0x73, 0xd6, 0x2b, 0x51, 0x54, 0x3b } };
const IID WF_VIEW_22 = { 0xdb75dfc7, 0xa857, 0x4632, { 0xa3, 0x98, 0x69, 0x69, 0xdd, 0xe2, 0x6c, 0x0a } };
const IID WF_SETTINGS_6 = { 0x11cb3acd, 0x9bc8, 0x43b8, { 0x83, 0xbf, 0xf4, 0x07, 0x53, 0x71, 0x4f, 0x87 } };
const IID WF_PROFILE_8 = { 0xfbf70c2f, 0xeb1f, 0x4383, { 0x85, 0xa0, 0x16, 0x3e, 0x92, 0x04, 0x40, 0x11 } };

// As on macOS: sites with videos refuse a page without an address, and scripts expect a store and a secure context.
#define ADDRESS L"http://webferatu.localhost/"

// The scripts speak to handlers as WebKit has them. At the start of a page there is no element yet.
static const char PAGE[] =
    "if(window===top){const raw=chrome.webview.postMessage.bind(chrome.webview),webkit={messageHandlers:{webferatu:{postMessage:s=>raw(s)},used:{postMessage:()=>raw('used:')},size:{postMessage:v=>raw(v==='ready'?'ready:':'size:'+v)}}};"
    WF_PAGE_JS ";const begin=()=>{" WF_SIZE_JS "};"
    "if(document.documentElement)begin();else new MutationObserver((_,o)=>{if(document.documentElement){o.disconnect();begin()}}).observe(document,{childList:true});"
    WF_USED_JS
    // Else WebView2 refuses them only after the request is out. A page can get around this: `goes` is the guard.
    ";navigation.addEventListener('navigate',e=>{if(e.cancelable&&!e.userInitiated&&!e.destination.sameDocument&&e.downloadRequest===null){e.preventDefault();raw('warn:webferatu: not opened: '+e.destination.url.slice(0,2000))}})}";

void wf_listen(void *object, int place, uint64_t life, WhenCalled f) {
    int64_t token;
    void *w = wf_when(life, f, 0);
    if (!w) return;
    CALL(object, place, (void *, void *, int64_t *), w, &token);
    RELEASE(w);
}

static void stop(Slot *s, int why) {
    if (s->panel) { wf_panel_stopped(s, why); return; }
    if (s->dead) return;
    s->dead = true;
    if (s->controller && wf_answers(s)) CALL_ENDS(s, s->controller, CONTROLLER_VISIBLE, (void *, BOOL), FALSE);
    wf_note(s, STOPPED, why, 0, 0, 0, NULL);
}

void wf_hangs(Slot *s) {
    if (s->hung) return;
    s->hung = true;
    if (!s->asked) s->asked = GetTickCount64();
    wf_stop_pointing(s);
    wf_ends_acting(s);
    wf_note(s, STOPPED, HUNG, 0, 0, 0, NULL);
}

void wf_used(Slot *s) {
    s->active = GetTickCount64();
    if (s->touched) return;
    s->touched = true;
    wf_note(s, TOUCHED, 0, 0, 0, 0, NULL);
}

static void answered(Slot *s, void *result, void *json, uint32_t data) {
    (void)result; (void)json; (void)data;
    s->asked = 0;
    if (s->hung) { s->hung = false; wf_note(s, AWAKE, 0, 0, 0, 0, NULL); }
}

// Not by ExecuteScript: for a page that is a click of a person, so it could open links.
void wf_ask(Slot *s, const wchar_t *text, bool waits, void *when) {
    char *t = wf_narrow(text);
    wchar_t *all = t ? wf_quoted(L"{\"userGesture\":false,\"expression\":", (const uint8_t *)t, strlen(t), waits ? L",\"awaitPromise\":true,\"returnByValue\":true}" : L"}") : NULL;
    if (all) CALL(s->view, VIEW_TOOLS, (void *, const wchar_t *, const wchar_t *, void *), L"Runtime.evaluate", all, when);
    free(all);
    free(t);
}

// Called every 5 seconds. Each question costs processor time, so a page where nothing happened for 30 seconds is asked once a minute.
void wf_watch(Window *w) {
    enum { PATIENCE = 4000 };
    static uint32_t turn;
    ULONGLONG now = GetTickCount64();
    turn++;
    for (Slot *s = wf_slots(); s; s = s->next) {
        if (s->in != w || !s->ready || s->dead || (s->panel && (s->veiled || wf_goes(s) || wf_stands_still(s)))) continue;
        if (s->asked) { if (now - s->asked >= PATIENCE) wf_hangs(s); continue; }
        if (now - s->active > 30000 && turn % 12) continue;
        void *w = wf_when(s->life, answered, 0);
        if (!w) continue;
        s->asked = now;
        wf_ask(s, L"1", false, w);
        RELEASE(w);
    }
}

static void ran(Slot *s, void *result, void *json, uint32_t ticket) {
    bool begun = SUCCEEDED((HRESULT)(intptr_t)result) && json && !wcsstr(json, L"\"exceptionDetails\"");
    if (!begun) wf_note(s, ANSWER, ticket, 0, 0, 0, "the script could not be read");
}

static void run_now(Slot *s, const wchar_t *text, uint32_t ticket) {
    void *w = ticket ? wf_when(s->life, ran, ticket) : NULL;
    wf_ask(s, text, false, w);
    RELEASE(w);
}

// Takes `text`.
static void run(Slot *s, wchar_t *text, uint32_t ticket) {
    Script *x = text && s && !s->dead && !s->ready ? calloc(1, sizeof *x) : NULL;
    if (x) {
        *x = (Script){ NULL, text, ticket };
        Script **at = &s->waiting;
        while (*at) at = &(*at)->next;
        *at = x;
        return;
    }
    if (text && s && !s->dead && s->ready) run_now(s, text, ticket);
    free(text);
}

static bool starts(const char *s, const char *with) { return !strncmp(s, with, strlen(with)); }

static void hear(Slot *s, char *t) {
    s->active = GetTickCount64();
    if (starts(t, "size:")) {
        double high = 0, wide = 0;
        if (_sscanf_l(t + 5, "%lf,%lf", wf_plain(), &high, &wide) != 2) return;
        s->wide = wide;
        // A page has no height while its scripts still load.
        if (high > 0) s->sized = true;
        wf_note(s, HEIGHT, high, wide, 0, 0, NULL);
    } else if (starts(t, "ready:")) {
        s->ready = true;
        while (s->waiting) { Script *x = s->waiting; s->waiting = x->next; run_now(s, x->text, x->ticket); free(x->text); free(x); }
    } else if (starts(t, "used:")) { wf_used(s); s->clicked = s->active; }
    else if (starts(t, "message:")) wf_note(s, MESSAGE, 0, 0, 0, 0, t + 8);
    else if (starts(t, "saved:")) wf_note(s, SAVED, 0, 0, 0, 0, t + 6);
    else if (starts(t, "unsaved:")) { wf_note(s, UNSAVED, 0, 0, 0, 0, NULL); wf_line(s, "error", t + 8); }
    else if (starts(t, "answer:")) {
        uint32_t ticket = 0, good = 0; int at = 0;
        if (sscanf(t + 7, "%u:%u:%n", &ticket, &good, &at) >= 2 && at) wf_note(s, ANSWER, ticket, good, 0, 0, t + 7 + at);
    } else if (starts(t, "error:not loaded: ")) wf_missing(s, t + 18);
    else if (starts(t, "log:") || starts(t, "info:") || starts(t, "warn:") || starts(t, "error:") || starts(t, "debug:")) wf_note(s, LINE, 0, 0, 0, 0, t);
}

static void told(Slot *s, void *sender, void *args, uint32_t data) {
    (void)sender; (void)data;
    wchar_t *text = NULL;
    if (s->dead || FAILED(CALL(args, MESSAGE_TEXT, (void *, wchar_t **), &text))) return;
    char *t = wf_narrow(text);
    if (t) hear(s, t);
    free(t);
    CoTaskMemFree(text);
}

static bool is_web(const wchar_t *a) { return !_wcsnicmp(a, L"http://", 7) || !_wcsnicmp(a, L"https://", 8); }

static void line_with(Slot *s, const char *before, const wchar_t *address) {
    char *a = wf_narrow(address), all[2100];
    snprintf(all, sizeof all, "%s%.2000s", before, a ? a : "");
    wf_line(s, "warn", all);
    free(a);
}

// For WebView2 a click counts for 5 seconds. A key is still down when its link opens.
static bool just_now(Slot *s) {
    enum { LONG_AGO = 1000 };
    bool key = s->in->keys == s->life && (GetAsyncKeyState(VK_RETURN) < 0 || GetAsyncKeyState(VK_SPACE) < 0);
    return key || GetTickCount64() - s->clicked < LONG_AGO;
}

static void link(Slot *s, const wchar_t *address, bool person) {
    person = person && just_now(s);
    bool plain = (is_web(address) || !_wcsnicmp(address, L"mailto:", 7)) && _wcsnicmp(address, ADDRESS, wcslen(ADDRESS));
    if (!person || !plain) { line_with(s, "webferatu: not opened: ", address); return; }
    char *a = wf_narrow(address);
    wf_note(s, LINK, 0, 0, 0, 0, a);
    free(a);
}

// The page loads once. A jump inside the page does not come here.
static void goes(Slot *s, void *sender, void *args, uint32_t data) {
    (void)sender; (void)data;
    if (!s->went) { s->went = true; return; }
    CALL(args, NAVIGATION_CANCEL, (void *, BOOL), TRUE);
    wchar_t *address = NULL; BOOL person = FALSE;
    CALL(args, NAVIGATION_ADDRESS, (void *, wchar_t **), &address);
    CALL(args, NAVIGATION_BY_PERSON, (void *, BOOL *), &person);
    if (address) link(s, address, person);
    CoTaskMemFree(address);
}

static void frame_goes(Slot *s, void *sender, void *args, uint32_t data) {
    (void)sender; (void)data;
    wchar_t *address = NULL;
    CALL(args, NAVIGATION_ADDRESS, (void *, wchar_t **), &address);
    bool inside = address && (!_wcsnicmp(address, L"about:", 6) || !_wcsnicmp(address, L"data:", 5) || !_wcsnicmp(address, L"blob:", 5));
    if (!inside && !(address && s->kind != NOTHING && is_web(address))) {
        CALL(args, NAVIGATION_CANCEL, (void *, BOOL), TRUE);
        line_with(s, "webferatu: no frame for: ", address);
    }
    CoTaskMemFree(address);
}

static void window_asked(Slot *s, void *sender, void *args, uint32_t data) {
    (void)sender; (void)data;
    wchar_t *address = NULL; BOOL person = FALSE;
    CALL(args, WINDOW_HANDLED, (void *, BOOL), TRUE);
    CALL(args, WINDOW_ADDRESS, (void *, wchar_t **), &address);
    CALL(args, WINDOW_BY_PERSON, (void *, BOOL *), &person);
    if (address) link(s, address, person);
    CoTaskMemFree(address);
}

static void permission_asked(Slot *s, void *sender, void *args, uint32_t data) {
    (void)s; (void)sender; (void)data;
    enum { DENY = 2 };
    CALL(args, PERMISSION_STATE, (void *, int), DENY);
}

static void download_asked(Slot *s, void *sender, void *args, uint32_t data) {
    (void)sender; (void)data;
    CALL(args, DOWNLOAD_CANCEL, (void *, BOOL), TRUE);
    CALL(args, DOWNLOAD_HANDLED, (void *, BOOL), TRUE);
    wf_line(s, "warn", "webferatu: downloads are not possible");
}

static void failed(Slot *s, void *sender, void *args, uint32_t data) {
    (void)sender; (void)data;
    enum { BROWSER, PAGE_PROCESS, SILENT };
    int kind = -1;
    CALL(args, FAILED_KIND, (void *, int *), &kind);
    if (kind == BROWSER && wf_owns(wf_browser(s), s->process)) wf_environment_gone(wf_browser(s));
    if (kind == BROWSER || kind == PAGE_PROCESS) stop(s, CRASHED);
    else if (kind == SILENT && !s->dead) wf_hangs(s);
}

// Rules of the browser for the page and all frames in it, which no script can take back. Without `allow-modals` there is no print panel.
// The others would open a window of the system that stops the app.
#define HEADERS L"Content-Type: text/html; charset=utf-8\r\nCache-Control: no-store\r\n" \
    L"Content-Security-Policy: sandbox allow-scripts allow-same-origin allow-forms allow-popups allow-popups-to-escape-sandbox allow-downloads allow-pointer-lock allow-orientation-lock allow-presentation allow-top-navigation allow-top-navigation-to-custom-protocols allow-storage-access-by-user-activation\r\n" \
    L"Permissions-Policy: publickey-credentials-get=(), publickey-credentials-create=(), identity-credentials-get=(), otp-credentials=(), payment=(), hid=(), serial=(), usb=(), bluetooth=()"

// All under our name comes from here: the page once, and nothing else. No server on this computer is asked.
static void requested(Slot *s, void *environment, void *args) {
    enum { DOCUMENT = 1 };
    int context = 0;
    CALL(args, REQUEST_CONTEXT, (void *, int *), &context);
    bool page = context == DOCUMENT && !s->served;
    void *response = NULL;
    IStream *body = page ? SHCreateMemStream((const BYTE *)s->html, (UINT)s->html_len) : NULL;
    CALL(environment, ENV_MAKE_RESPONSE, (void *, IStream *, int, const wchar_t *, const wchar_t *, void **), body, page ? 200 : 404, page ? L"OK" : L"Not Found", HEADERS, &response);
    if (response) CALL(args, REQUEST_RESPONSE, (void *, void *), response);
    RELEASE(response);
    if (body) body->lpVtbl->Release(body);
    if (!page) return;
    s->served = true;
    free(s->html);
    s->html = NULL;
}
static void request_asked(Slot *s, void *view, void *args, uint32_t data) {
    enum { VIEW_ENVIRONMENT = 67 };
    (void)data;
    void *environment = NULL, *wide_view = NULL;
    if (FAILED(QUERY(view, &WF_VIEW_22, &wide_view))) return;
    CALL(wide_view, VIEW_ENVIRONMENT, (void *, void **), &environment);
    if (environment) requested(s, environment, args);
    RELEASE(environment);
    RELEASE(wide_view);
}

void *wf_profile(Slot *s) {
    void *plain = NULL, *p = NULL;
    if (s->view) CALL(s->view, VIEW_PROFILE, (void *, void **), &plain);
    if (plain) QUERY(plain, &WF_PROFILE_8, &p);
    RELEASE(plain);
    return p;
}

// The look of the profile changed nothing in a page that is open.
static void look(Slot *s) {
    if (!s->view) return;
    const wchar_t *media = s->dark ? L"{\"features\":[{\"name\":\"prefers-color-scheme\",\"value\":\"dark\"}]}" : L"{\"features\":[{\"name\":\"prefers-color-scheme\",\"value\":\"light\"}]}";
    CALL(s->view, VIEW_TOOLS, (void *, const wchar_t *, const wchar_t *, void *), L"Emulation.setEmulatedMedia", media, NULL);
}

static void set_up(Slot *s) {
    void *plain = NULL, *settings = NULL;
    CALL(s->view, VIEW_SETTINGS, (void *, void **), &plain);
    if (plain) QUERY(plain, &WF_SETTINGS_6, &settings);
    RELEASE(plain);
    if (!settings) return;
    const int off[] = { SETTINGS_DIALOGS, SETTINGS_STATUS, SETTINGS_TOOLS, SETTINGS_MENUS, SETTINGS_HOST_OBJECTS, SETTINGS_ZOOM, SETTINGS_BROWSER_KEYS, SETTINGS_PASSWORDS, SETTINGS_FILL_IN, SETTINGS_PINCH, SETTINGS_SWIPE };
    for (size_t i = 0; i < sizeof off / sizeof *off; i++) CALL(settings, off[i], (void *, BOOL), FALSE);
    RELEASE(settings);
}

static void scripted(Slot *s, void *result, void *name, uint32_t data) {
    (void)name; (void)data;
    if (FAILED((HRESULT)(intptr_t)result)) { stop(s, UNGUARDED); return; }
    CALL(s->view, VIEW_NAVIGATE, (void *, const wchar_t *), ADDRESS);
}

static bool script(Slot *s, const char *text, WhenCalled then) {
    wchar_t *t = wf_wide(text, strlen(text));
    void *w = then ? wf_when(s->life, then, 0) : NULL;
    bool good = t && SUCCEEDED(CALL(s->view, VIEW_ADD_SCRIPT, (void *, const wchar_t *, void *), t, w));
    RELEASE(w);
    free(t);
    return good;
}

static void tool(Slot *s, const wchar_t *session, const wchar_t *name, const wchar_t *with) {
    CALL(s->view, VIEW_TOOLS_IN, (void *, const wchar_t *, const wchar_t *, const wchar_t *, void *), session, name, with, NULL);
}

// A window to choose a file would be one of the system. Without `Page.enable` the second call changes nothing.
// A frame of another site is a page of its own for these tools, and so are the frames in it, and workers. For a picture each waits until all it asks for is heard.
static void no_files_in(Slot *s, const wchar_t *session) {
    tool(s, session, L"Page.enable", L"{}");
    tool(s, session, L"Page.setInterceptFileChooserDialog", L"{\"enabled\":true,\"cancel\":true}");
    if (s->follows) tool(s, session, L"Network.enable", L"{}");
    tool(s, session, L"Target.setAutoAttach", s->follows ? L"{\"autoAttach\":true,\"waitForDebuggerOnStart\":true,\"flatten\":true}" : L"{\"autoAttach\":true,\"waitForDebuggerOnStart\":false,\"flatten\":true}");
    if (*session) tool(s, session, L"Runtime.runIfWaitingForDebugger", L"{}");
}

static void frame_came(Slot *s, void *sender, void *args, uint32_t data) {
    (void)sender; (void)data;
    static const wchar_t before[] = L"\"sessionId\":\"";
    wchar_t *json = NULL;
    CALL(args, TOOLS_JSON, (void *, wchar_t **), &json);
    wchar_t *at = json ? wcsstr(json, before) : NULL, *end = at ? wcschr(at += wcslen(before), '"') : NULL;
    if (end) { *end = 0; no_files_in(s, at); }
    CoTaskMemFree(json);
}

static void no_files(Slot *s) {
    void *frames = NULL;
    CALL(s->view, VIEW_TOOLS_EVENT, (void *, const wchar_t *, void **), L"Target.attachedToTarget", &frames);
    if (frames) wf_listen(frames, TOOLS_ON, s->life, frame_came);
    RELEASE(frames);
    no_files_in(s, L"");
}

void wf_close_controller(void *composition) {
    void *controller = NULL;
    QUERY(composition, &WF_CONTROLLER_3, &controller);
    if (controller) CALL(controller, CONTROLLER_CLOSE, (void *));
    RELEASE(controller);
}

void wf_made(Slot *s, void *result, void *composition, uint32_t data) {
    void *view = NULL;
    // Two browsers were asked, and the other one was first, or may still come.
    bool late = s->panel && data != s->tries;
    if (s->composition || late) { if (composition) wf_close_controller(composition); return; }
    if (s->panel && wf_panel_turns(s, (HRESULT)(intptr_t)result)) return;
    if (FAILED((HRESULT)(intptr_t)result) || !composition) { if (data == s->tries) stop(s, CRASHED); return; }
    CALL(composition, 1, (void *));
    s->composition = composition;
    QUERY(composition, &WF_CONTROLLER_3, &s->controller);
    if (s->controller) CALL(s->controller, CONTROLLER_VIEW, (void *, void **), &view);
    if (view) QUERY(view, &WF_VIEW_22, &s->view);
    RELEASE(view);
    if (!s->view) { stop(s, CRASHED); return; }
    if (s->panel) { wf_panel_made(s); return; }
    wf_own_browser(s);
    set_up(s);
    CALL(s->controller, CONTROLLER_OWN_SCALE, (void *, BOOL), FALSE);
    wf_listen(s->view, VIEW_ON_NAVIGATION, s->life, goes);
    wf_listen(s->view, VIEW_ON_FRAME, s->life, frame_goes);
    wf_listen(s->view, VIEW_ON_WINDOW, s->life, window_asked);
    wf_listen(s->view, VIEW_ON_PERMISSION, s->life, permission_asked);
    wf_listen(s->view, VIEW_ON_DOWNLOAD, s->life, download_asked);
    wf_listen(s->view, VIEW_ON_FAILED, s->life, failed);
    wf_listen(s->view, VIEW_ON_MESSAGE, s->life, told);
    wf_listen(s->view, VIEW_ON_REQUEST, s->life, request_asked);
    look(s);
    wf_hear_page(s);
    wf_stand(s);
    wf_commit(s->in);
    enum { ANY = 0, ANYWHERE = -1 };
    bool good = SUCCEEDED(CALL(s->view, VIEW_FILTER, (void *, const wchar_t *, int, int), ADDRESS L"*", ANY, ANYWHERE));
    if (s->follows) wf_follow_loads(s);
    no_files(s);
    if (s->kind != ALL_OF_IT) good = good && script(s, WF_GUARD_JS, NULL);
    good = good && script(s, WF_NO_QUESTIONS_JS, NULL) && script(s, PAGE, scripted);
    if (!good) stop(s, UNGUARDED);
}

// Each page has a profile of its own in memory: its store, and so its processes, are shared with no other.
static HRESULT make(void *environment, HWND parent, const wchar_t *name, bool memory, void *w) {
    void *options = NULL;
    HRESULT r = CALL(environment, ENV_CONTROLLER_OPTIONS, (void *, void **), &options);
    if (SUCCEEDED(r)) r = CALL(options, OPTIONS_PROFILE, (void *, const wchar_t *), name);
    if (SUCCEEDED(r)) r = CALL(options, OPTIONS_PRIVATE, (void *, BOOL), memory);
    if (SUCCEEDED(r)) r = CALL(environment, ENV_MAKE_COMPOSITION, (void *, HWND, void *, void *), parent, options, w);
    RELEASE(options);
    return r;
}

static void name_private(wchar_t *out, uint64_t life) { swprintf(out, 72, L"w%lu-%llu", GetCurrentProcessId(), (unsigned long long)life); }

HRESULT wf_make(void *environment, HWND parent, uint64_t life, void *w) {
    wchar_t name[72];
    name_private(name, life);
    return make(environment, parent, name, true, w);
}

void wf_begin(Slot *s, void *environment) {
    wchar_t name[72];
    bool memory = true;
    name_private(name, s->life);
    if (s->panel && !wf_panel_options(s, name, &memory)) return;
    void *w = wf_when(s->life, wf_made, ++s->tries);
    s->asked_for = true;
    HRESULT r = make(environment, s->in->hwnd, name, memory, w);
    RELEASE(w);
    if (FAILED(r)) stop(s, CRASHED);
}

void wf_close_page(Slot *s) {
    if (s->controller) CALL_ENDS(s, s->controller, CONTROLLER_CLOSE, (void *));
    if (s->controller && s->panel) wf_store_left(s);
    RELEASE(s->view);
    RELEASE(s->controller);
    RELEASE(s->composition);
}

// Nothing holds or ends the browser of the panels: it writes their stores, and goes by itself.
static void shut_panel(Slot *s) {
    void *p = wf_panel_ends(s) ? wf_profile(s) : NULL;
    s->shut = true;
    wf_close_page(s);
    if (p) CALL(p, PROFILE_DELETE, (void *));
    RELEASE(p);
}

void wf_shut(Slot *s, bool keep) {
    if (s->shut) return;
    s->shut = true;
    for (Slot *x = wf_slots(); x; x = x->next) if (x != s && wf_browser(x) == wf_browser(s) && !x->shut) keep = false;
    keep = keep && s->controller && wf_keep(wf_browser(s), wf_environment_now(wf_browser(s)), wf_keeper_parent());
    void *p = wf_profile(s);
    if (s->controller) CALL_ENDS(s, s->controller, CONTROLLER_CLOSE, (void *));
    if (p) CALL(p, PROFILE_DELETE, (void *));
    RELEASE(p);
    if (!keep) wf_environment_rest(wf_browser(s));
}

void wf_end(Slot *s) {
    s->dead = true;
    if (s->panel) { shut_panel(s); return; }
    wf_shut(s, true);
    RELEASE(s->view);
    RELEASE(s->controller);
    RELEASE(s->composition);
}

void webferatu_style(uint64_t window, uint32_t n, const uint8_t *css, size_t len, uint32_t dark) {
    Slot *s = wf_find(window, n);
    if (s) { s->dark = dark; look(s); }
    run(s, wf_quoted(L"(()=>{const css=", css, len, L";let s=document.getElementById('webferatu-theme');if(!s){s=document.createElement('style');s.id='webferatu-theme';document.head.prepend(s)}s.textContent=css})()"), 0);
}

void webferatu_tell(uint64_t window, uint32_t n, const uint8_t *json, size_t len) {
    run(wf_find(window, n), wf_quoted(L"try{webferatu.onmessage?.(JSON.parse(", json, len, L"))}catch(e){console.error(e)}"), 0);
}

void webferatu_run(uint64_t window, uint32_t n, const uint8_t *script, size_t len, uint32_t ticket) {
    Slot *s = wf_find(window, n);
    if (s && s->panel) { wf_panel_run(s, script, len, ticket); return; }
    wchar_t *body = wf_wide((const char *)script, len), *all = body ? malloc((wcslen(body) + 400) * sizeof *all) : NULL;
    if (all) swprintf(all, wcslen(body) + 400, L"(async()=>{%ls\n})().then(v=>{const s=JSON.stringify(v===undefined?null:v);chrome.webview.postMessage('answer:%u:'+(s===undefined?'0:the answer is no JSON':'1:'+s))},e=>chrome.webview.postMessage('answer:%u:0:'+String(e)));1", body, ticket, ticket);
    free(body);
    if (s && ticket) s->owed++;
    run(s, all, ticket);
}
