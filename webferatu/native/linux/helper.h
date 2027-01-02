// The helper process: WebKit draws each page into memory, and no window of it is ever on the screen.
#pragma once
#include "gtk.h"
#include "wire.h"

typedef struct Script { struct Script *next; int kind; uint32_t ticket; char *text; } Script;

// As on macOS: sites with videos refuse a page without an address, and scripts expect a store and a secure context.
#define WF_ADDRESS "http://webferatu.localhost/"
#define WF_WORLD "webferatu"

typedef struct Page {
    struct Page *next;
    // Only its own script knows it, so a frame cannot speak for the page.
    char secret[33];
    uint32_t n;
    Object *window, *view, *manager;
    char *html;
    bool online, local, dark, began, loaded, ready, sized, hung, dead, used, shown, inside, keys, wants_keys;
    Script *waiting;
    // helper.c: bytes that it said of late, and those without its secret. How old its last word was when we read it, in ms.
    size_t talked, strays;
    double behind;
    uint64_t heard;
    // What it said since `since`, for each ms of its own clock. Times `behind` that is about what lies here unread.
    double since, pace;
    // What it saved, and then could not, while the line to the app was full.
    char *save;
    bool unsaved;
    // In pixels of the picture. `dots`: how many make a pixel of the page.
    int w, h;
    double dots;
    // How many make a point of the panel.
    double scale;
    // Where the pointer is, as GTK counts.
    double x, y;
    // In milliseconds of our clock: the last click or key, the last click in the page itself and not in a frame, the last sign of life, the question that waits for an answer.
    uint64_t touched, clicked, active, asked, last_asked;
    Object *menu;
    // paint.c: what WebKit painted, and the same as `ui` wants it, which the app can read.
    void *surface;
    uint8_t *shared;
    size_t shared_room;
    int painted_w, painted_h;
    Box dirty;
    // The app still reads the last picture.
    bool taken_by_app, painting;
    Rgba ground;
    // For a picture, so nobody sees it. `over`: that has been sent. How many lines it said: talk, errors, and ours.
    bool for_picture, over, follows;
    int lines[3];
    // The number of its last height, and of the last that the app has answered with a size.
    uint32_t heights, measured;
    // `near`: the app wants it awake. One that gets its picture taken is so too.
    bool near;
    int shots;
    // How often it painted something new, and how often it asked the web or had an answer.
    uint64_t frames, traffic;
    // When it asked the web last, or had an answer.
    uint64_t talked_web;
    // Only a panel has it.
    struct Panel *panel;
    struct Load *loads;
    struct Text *missing;
    int missing_count;
} Page;

// The console script lets a page say some more once a turn of this has come back. Here it comes back when all that was said before it is read, so what lies here unread stays small.
#define WF_TURN_JS "ends=window.webkit.messageHandlers.webferatuTurn,MessageChannel=function(){this.port1={};this.port2={postMessage:()=>ends.postMessage(0).then(()=>this.port1.onmessage(),()=>{})}}"

// What the pointer looks like, for each frame. And no drag, which would be one of the system: for an agent its guard in act_js.h plays it.
#define WF_CURSOR_JS \
    "{const tell=webkit.messageHandlers.used;" \
    "let seen=0;const kind=e=>{const t=e.target;if(!(t instanceof Element))return 0;const c=getComputedStyle(t).cursor;" \
    "if(c==='pointer')return 1;if(c==='text')return 2;if(c==='ew-resize'||c==='col-resize')return 3;if(c==='ns-resize'||c==='row-resize')return 4;if(c!=='auto')return 0;" \
    "if(t.closest('a[href]'))return 1;if(t.isContentEditable||t.matches('textarea,input:not([type=button],[type=submit],[type=reset],[type=checkbox],[type=radio],[type=range],[type=color],[type=file],[type=image])'))return 2;" \
    "const at=document.caretRangeFromPoint?.(e.clientX,e.clientY);if(at?.startContainer.nodeType!==3||getComputedStyle(t).userSelect==='none')return 0;" \
    "const r=document.createRange();r.selectNodeContents(at.startContainer);return [...r.getClientRects()].some(b=>e.clientX>=b.left&&e.clientX<=b.right&&e.clientY>=b.top&&e.clientY<=b.bottom)?2:0};" \
    "addEventListener('mousemove',e=>{const k=kind(e);if(k!==seen){seen=k;tell.postMessage('cursor:'+k)}},{capture:true,passive:true});" \
    "addEventListener('dragstart',e=>{if(!e.isTrusted)return;e.preventDefault();const g=globalThis[Symbol.for('webferatu.guard')];if(!g)return;e.stopImmediatePropagation();" \
     "const to=e.composedPath()[0],data=new DataTransfer,from=e.dataTransfer;for(const t of from.types)if(t!=='Files')data.setData(t,from.getData(t));" \
     "if(EventTarget.prototype.dispatchEvent.call(to,new DragEvent('dragstart',{bubbles:true,composed:true,cancelable:true,clientX:e.clientX,clientY:e.clientY,screenX:e.screenX,screenY:e.screenY,buttons:1,dataTransfer:data})))g.drag??={data,e:to}},true)}"

// helper.c
extern Wire wf_wire;
uint64_t wf_now(void);
void wf_say(Page *p, uint32_t kind, double a, double b, double c, double d, const char *text);
// For the clipboard: see `COPIED`.
void wf_copied(const char *text, bool keep);
void wf_line(Page *p, const char *level, const char *text);
void wf_say_bytes(Page *p, uint32_t kind, double a, double b, double c, double d, const void *bytes, size_t len);
Page *wf_page(uint32_t n);
Page *wf_pages(void);
Page *wf_new_page(uint32_t n);
// A page that talks faster than we read fills this process, which all pages need. `sent`: when it said this, in ms since 1970, or 0. False: the page has been ended.
bool wf_hears(Page *p, size_t said, double sent);
// A page that is gone answers nothing any more, so what comes late looks here.
bool wf_lives(Page *p);
Page *wf_page_of(Object *view);

// view.c
void wf_open(Page *p);
void wf_stand(Page *p, int w, int h, double dots, bool shown);
void wf_end(Page *p);
void wf_stop(Page *p, int why);
// With a line for the app, which hears it also when much else was lost.
void wf_stop_for(Page *p, int why, const char *line);
// RUN, TELL or STYLE: now, or when the page is ready.
void wf_script(Page *p, int kind, uint32_t ticket, const char *text);
void wf_watch(Page *p);
// The page is there: what waited for it runs.
void wf_ready(Page *p);
void wf_when_read(Page *p);
void wf_add_script(Page *p, const char *text, int frames, const char *world);
bool wf_hear_scripts(Page *p);
// WebKit can have its sandbox here.
bool wf_rooms(void);
// In our own world. `with` is a text that the script finds as `v`.
void wf_ours(Page *p, const char *script, const char *with);

// guard.c
// Calls back when the page may load.
void wf_guard(Page *p, Object *settings, void (*then)(Page *p, bool good));
void wf_leave_out(Object *settings, bool way_out);
bool wf_may_reach(Page *p, const char *address);

// paint.c
int wf_draws(Object *view, void *cairo, Page *p);
void wf_paint(Page *p);
void wf_no_paint(Page *p);
// This part has to be painted again, in pixels.
void wf_soil(Page *p, Box b);
// All of it, on a color. The caller destroys it.
void *wf_whole(Page *p, Rgba ground);

// loads.c
void wf_follow_loads(Page *p);
void wf_tell_open(Page *p);
void wf_missing(Page *p, const char *what);
void wf_forget_loads(Page *p);
// A request that is not older than this waits for its answer.
bool wf_waits_for_web(Page *p, uint64_t most);

// shot.c: a picture of the page, when it rests or after `within` seconds. 0: as it is now. `high`: of a page that has told no height.
void wf_shoot(Page *p, double within, double high, const char *color);
// As PNG, which takes long, so later. It destroys the surface. Without `png`: there was no memory.
void wf_pack(void *surface, void (*then)(void *data, const uint8_t *png, size_t len), void *data);

// window.c
Object *wf_new_window(void);

// hands.c
void wf_hold_view(Page *p);
void wf_mouse(Page *p, int kind, double x, double y, uint32_t button, uint32_t mods);
void wf_wheel(Page *p, double right, double down, uint32_t mods);
void wf_type(Page *p, uint32_t code, uint32_t letter, uint32_t mods, double key);
void wf_keys(Page *p, bool on);
void wf_paste(Page *p, const char *text);
void wf_hear_copies(bool for_pictures);
// From an agent: `x` and `y` in points. Each press with `clicks` of 1 is a new click, a move with 0 is one of a drag. Nothing else of the person's mouse and keys changes.
void wf_agent_mouse(Page *p, int kind, double x, double y, uint32_t button, int clicks);
void wf_agent_key(Page *p, uint32_t name, uint32_t state);
// For the page it is a click or a key of a person.
void wf_agent_touches(Page *p);

// screen.c: GTK gets a screen that only we know, before it starts.
bool wf_no_screen(void);

// list.c: the list of a `<select>`, drawn in the page.
int wf_lists(Object *view, Object *menu, void *event, Box *at, Page *p);
void wf_picked(Page *p, int item);
// An agent uses it just now, so nothing may open: this was stopped.
bool wf_agent_works(Page *p);
void wf_no_list(Page *p);
