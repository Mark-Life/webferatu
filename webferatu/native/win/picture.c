// Pictures: of a widget that is open, or of a page in a window that is never opened. The rules are those of native/picture.m.
#include "win.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// A page is at rest when it looked the same for `STILL` ms and `LOOKS` looks, and asked the web for nothing in that time.
// `ANSWERS` is for its last answer: one with an endless script never gives it. `DRAWS` is for the picture itself: a large one takes long without a graphics card. `STARTS` is for WebView2 itself, whose first start can take many seconds.
enum { EVERY = 100, STILL = 500, LOOKS = 4, LOADS = 10, ANSWERS = 2000, DRAWS = 15000, STARTS = 60000, TICK = 30 };
// A browser that has made no page after `SILENT` ms may never do it, so another one is asked. `FLOOD`: so long a page may talk without a pause.
enum { SILENT = 10000, FLOOD = 2000 };
enum { READY = 0, IS_MOVING, TIME_UP, NOW, WAITING, NO_ANSWER };
// The first three wait for the page to rest. `PAINTS`: it has its last color, and is drawn with it.
enum { BEGINS, RESTS, ASKED, LOOKED, LAST, PAINTS, TAKEN_ONES };

typedef struct Shot {
    struct Shot *next;
    uint64_t life;
    char *color;
    float within;
    bool done, loaded;
    int phase, why, same, restless;
    // What it waits for. An answer to an older question finds nothing.
    uint32_t turn;
    ULONGLONG again, until, same_since;
    uint64_t look, traffic;
} Shot;
static Shot *shots;
static UINT_PTR timer;
static uint32_t turns;
// When all were looked at. Since when there was always something to hear, or 0.
static ULONGLONG looked, talks;

// An element with the name `fonts` hides `document.fonts`, also from our scripts. So these come from the prototype.
#define OWN_JS L"const own=k=>Reflect.get(Document.prototype,k,document),frames=()=>new Promise(f=>requestAnimationFrame(()=>requestAnimationFrame(f)));"

// Two frames between two looks: a page that had no time to move is not one at rest.
static const wchar_t REST_JS[] = L"(async()=>{" OWN_JS L"await frames();"
    L"return own('readyState')!=='complete'||own('fonts').status!=='loaded'?'0':own('getAnimations').call(document).some(a=>a.playState==='running'&&a.timeline===own('timeline'))?'1':'2'})()";

// The color behind the page, in numbers. Then the fonts that did not load, which no event tells.
static const wchar_t LAST_JS[] = L";" OWN_JS L"await Promise.race([frames(),new Promise(f=>setTimeout(f,500))]);"
    L"const c=own('createElement').call(document,'canvas').getContext('2d',{willReadFrequently:true});c.fillStyle=ground;c.fillRect(0,0,1,1);c.fillStyle=color;c.fillRect(0,0,1,1);"
    L"const all=[...c.getImageData(0,0,1,1).data.slice(0,3)];for(const f of own('fonts'))if(f.status==='error')all.push('font '+f.family);return all.join('\\n')})()";

static Shot *waits_for(uint32_t turn) { Shot *x = shots; while (x && (x->done || x->turn != turn)) x = x->next; return x; }

static void finish(Shot *x, Slot *s, int why, uint8_t *png, size_t len) {
    x->done = true;
    // `ui` reads all that a page says before it goes on. So one without end would never let it close the page.
    if (s->room) {
        enum { MUCH = 100 };
        s->over = true;
        bool flood = why == NO_ANSWER && s->heard > MUCH;
        if (flood) wf_environment_leave(s);
        wf_shut(s, !flood);
    }
    wf_picture(s, png ? s->page.w : 0, png ? s->page.h : 0, why, png, len);
}

static void ask(Shot *x, Slot *s, int phase, const wchar_t *script, WhenCalled f) {
    x->phase = phase; x->turn = ++turns;
    void *w = wf_when(s->life, f, x->turn);
    wf_ask(s, script, true, w);
    RELEASE(w);
}

static wchar_t *answer(void *result, const wchar_t *json) {
    return SUCCEEDED((HRESULT)(intptr_t)result) ? wf_string(wf_member(wf_member(json, L"result"), L"value")) : NULL;
}

static void drawn(Slot *s, void *result, void *json, uint32_t turn);
static void draw(Shot *x, Slot *s, int phase) {
    x->phase = phase; x->turn = ++turns;
    void *w = wf_when(s->life, drawn, x->turn);
    CALL(s->view, VIEW_TOOLS, (void *, const wchar_t *, const wchar_t *, void *), L"Page.captureScreenshot",
        phase == TAKEN_ONES ? L"{\"format\":\"png\"}" : L"{\"format\":\"jpeg\",\"quality\":80,\"optimizeForSpeed\":true}", w);
    RELEASE(w);
}

static void rest(Shot *x) { x->phase = RESTS; x->again = GetTickCount64() + EVERY; }

static void color_came(Slot *s, void *result, void *json, uint32_t turn) {
    Shot *x = waits_for(turn);
    if (!x) return;
    wchar_t *wide = answer(result, json);
    char *all = wf_narrow(wide), *next = NULL;
    int c[3] = { 255, 255, 255 }, i = 0;
    for (char *line = all ? strtok_s(all, "\n", &next) : NULL; line; line = strtok_s(NULL, "\n", &next), i++) if (i < 3) c[i] = atoi(line); else wf_missing(s, line);
    free(all); free(wide);
    // Else it has the color of the app already.
    if (!s->ground) CALL(s->controller, CONTROLLER_BACKGROUND, (void *, Color), ((Color){ 255, (BYTE)c[0], (BYTE)c[1], (BYTE)c[2] }));
    x->phase = PAINTS;
    x->again = GetTickCount64() + (s->ground ? 0 : EVERY);
    x->until = GetTickCount64() + DRAWS;
}

static void take(Shot *x, Slot *s, int why) {
    x->why = why;
    x->until = GetTickCount64() + ANSWERS;
    // An empty page has told no height: it gets the whole place now.
    s->sized = true;
    wf_stand(s);
    wchar_t *script = wf_quoted(s->dark ? L"(async()=>{const ground='#000',color=" : L"(async()=>{const ground='#fff',color=", (const uint8_t *)x->color, strlen(x->color), LAST_JS);
    if (script) ask(x, s, LAST, script, color_came);
    free(script);
}

static void time_is_up(Shot *x, Slot *s) {
    wf_tell_open(s);
    take(x, s, !x->loaded ? TIME_UP : wf_asks(s) ? WAITING : x->restless ? x->restless : TIME_UP);
}

static uint64_t print_of(const wchar_t *picture, RECT size) {
    uint64_t h = 14695981039346656037u;
    for (const wchar_t *c = picture + 1; *c && *c != '"'; c++) h = (h ^ *c) * 1099511628211u;
    h = (h ^ (uint64_t)(size.right - size.left)) * 1099511628211u;
    return (h ^ (uint64_t)(size.bottom - size.top)) * 1099511628211u;
}

static void compare(Shot *x, Slot *s, uint64_t look, bool moves) {
    ULONGLONG t = GetTickCount64();
    bool other = moves || (x->look && look && x->look != look), asks = wf_asks(s) || x->traffic != s->traffic;
    if (!x->look || other || asks) { x->look = look; x->same_since = t; x->same = 0; x->restless = other ? IS_MOVING : asks ? WAITING : TIME_UP; x->traffic = s->traffic; }
    x->same++;
    if (look && x->same >= LOOKS && t - x->same_since >= STILL) take(x, s, READY); else rest(x);
}

// The size in the PNG: a page that has just got another one can still be drawn in the old.
static bool fits(Slot *s, const uint8_t *png, size_t len) {
    if (len < 24) return false;
    LONG w = png[16] << 24 | png[17] << 16 | png[18] << 8 | png[19], h = png[20] << 24 | png[21] << 16 | png[22] << 8 | png[23];
    return labs(w - (s->bounds.right - s->bounds.left)) <= 1 && labs(h - (s->bounds.bottom - s->bounds.top)) <= 1;
}

static void drawn(Slot *s, void *result, void *json, uint32_t turn) {
    Shot *x = waits_for(turn);
    if (!x) return;
    const wchar_t *data = SUCCEEDED((HRESULT)(intptr_t)result) ? wf_member(json, L"data") : NULL;
    if (x->phase == LOOKED) { compare(x, s, data ? print_of(data, s->bounds) : 0, false); return; }
    size_t len = 0;
    uint8_t *png = wf_bytes(data, &len);
    if (png && fits(s, png, len)) { finish(x, s, x->why, png, len); return; }
    free(png);
    x->phase = PAINTS; x->again = GetTickCount64() + EVERY;
}

static void rests(Slot *s, void *result, void *json, uint32_t turn) {
    Shot *x = waits_for(turn);
    if (!x) return;
    wchar_t *now = answer(result, json);
    x->loaded = now && *now != '0';
    if (!x->loaded) rest(x);
    else if (*now == '1') compare(x, s, 1, true);
    else draw(x, s, LOOKED);
    free(now);
}

static void step(Shot *x, Slot *s, ULONGLONG now) {
    if (x->phase == BEGINS) {
        if (!s->went && now < x->until) {
            if (!x->again) x->again = now + SILENT;
            if (now >= x->again) { x->again = now + SILENT; wf_environment_again(s); }
            return;
        }
        if (!s->went) { finish(x, s, NO_ANSWER, NULL, 0); return; }
        if (x->within <= 0) { x->again = 0; take(x, s, NOW); return; }
        x->until = now + (ULONGLONG)(x->within * 1000);
        x->phase = RESTS; x->again = 0;
    }
    if (now >= x->until) { if (x->phase < LAST) time_is_up(x, s); else finish(x, s, NO_ANSWER, NULL, 0); return; }
    if (now < x->again) return;
    if (x->phase == PAINTS) draw(x, s, TAKEN_ONES);
    if (x->phase == RESTS) { if (s->ready) ask(x, s, ASKED, REST_JS, rests); else rest(x); }
}

// The page has the colors of before again, and may be hidden.
static void let_go(Slot *s) {
    if (--s->shots) return;
    wf_paint_ground(s);
    wf_stand(s);
    wf_commit(s->in);
}

static void look_at_all(void) {
    static bool inside;
    if (inside) return;
    inside = true;
    looked = GetTickCount64();
    for (Shot *x = shots; x; x = x->next) {
        Slot *s = wf_living(x->life);
        if (!s || s->dead) x->done = true;
        else if (!x->done) step(x, s, GetTickCount64());
    }
    for (Shot **at = &shots; *at;) {
        Shot *x = *at;
        if (!x->done) { at = &x->next; continue; }
        *at = x->next;
        Slot *s = wf_living(x->life);
        if (s) let_go(s);
        free(x->color); free(x);
    }
    if (!shots) { KillTimer(NULL, timer); timer = 0; }
    inside = false;
}

// Windows gives a timer only when there is nothing else to hear.
static void CALLBACK tick(HWND hwnd, UINT m, UINT_PTR id, DWORD t) {
    (void)hwnd; (void)m; (void)id; (void)t;
    talks = 0;
    look_at_all();
}

// The queue of a page that talks faster than we hear grows without end, however long `within` is.
static void end_loudest(void) {
    Slot *most = NULL;
    for (Slot *s = wf_slots(); s; s = s->next) if (!s->over && (!most || s->heard > most->heard)) most = s;
    Shot *x = shots;
    while (x && most && (x->done || x->life != most->life)) x = x->next;
    if (x && most->room) { wf_line(most, "error", "webferatu: the page talks without end"); finish(x, most, NO_ANSWER, NULL, 0); }
}

bool wf_heard(Slot *s) {
    s->heard++;
    if (!shots) return !s->over;
    ULONGLONG now = GetTickCount64();
    if (!talks) talks = now;
    if (now - talks >= FLOOD) { talks = now; end_loudest(); }
    if (now - looked >= TICK) look_at_all();
    return !s->over;
}

void webferatu_picture(uint64_t window, uint32_t n, float within, const uint8_t *color, size_t len) {
    Slot *s = wf_find(window, n);
    Shot *x = s && !s->dead ? calloc(1, sizeof *x) : NULL;
    if (!x) return;
    x->life = s->life;
    x->color = calloc(len + 1, 1);
    if (!x->color) { free(x); return; }
    memcpy(x->color, color, len);
    if (within <= 0 && !s->ready) {
        within = LOADS;
        if (!s->follows) { s->follows = true; if (s->view) wf_follow_loads(s); }
    }
    x->within = within;
    x->until = GetTickCount64() + STARTS;
    s->shots++;
    // One that stands nowhere gets a place, but is not shown.
    if (!s->zoom) { s->page = (Rect4){ 0, 0, 640, 480 }; s->zoom = 1; }
    wf_stand(s);
    Shot **at = &shots;
    while (*at) at = &(*at)->next;
    *at = x;
    if (!timer) timer = SetTimer(NULL, 0, TICK, tick);
}

// For a program without a window of `ui`.
void webferatu_wait(double seconds) {
    MSG m;
    MsgWaitForMultipleObjectsEx(0, NULL, (DWORD)(seconds * 1000), QS_ALLINPUT, MWMO_INPUTAVAILABLE);
    ULONGLONG until = GetTickCount64() + 50;
    while (GetTickCount64() < until && PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); }
}
