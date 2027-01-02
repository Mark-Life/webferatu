// The helper process: WebKit draws each page into memory, and no window of it is ever on the screen.
#pragma once
#include "gtk.h"
#include "wire.h"

typedef struct Script { struct Script *next; int kind; uint32_t ticket; char *text; } Script;

typedef struct Page {
    struct Page *next;
    // Only its own script knows it, so a frame cannot speak for the page.
    char secret[33];
    uint32_t n;
    Object *window, *view, *manager;
    char *html;
    bool online, local, began, loaded, ready, sized, hung, dead, used, shown, inside, keys;
    Script *waiting;
    // Bytes that it said of late.
    size_t talked;
    // In pixels of the picture. `dots`: how many make a pixel of the page.
    int w, h;
    double dots;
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
} Page;

// helper.c
extern Wire wf_wire;
uint64_t wf_now(void);
void wf_say(Page *p, uint32_t kind, double a, double b, double c, double d, const char *text);
// For the clipboard: see `COPIED`.
void wf_copied(const char *text, bool keep);
void wf_line(Page *p, const char *level, const char *text);
Page *wf_page(uint32_t n);
// A page that talks faster than we read fills this process, which all pages need. True when that was this one: it has been ended.
bool wf_floods(Page *p, size_t said);
// A page that is gone answers nothing any more, so what comes late looks here.
bool wf_lives(Page *p);
Page *wf_page_of(Object *view);

// view.c
void wf_open(Page *p, bool dark);
void wf_stand(Page *p, int w, int h, double dots, bool shown);
void wf_end(Page *p);
void wf_stop(Page *p, int why);
// RUN, TELL or STYLE: now, or when the page is ready.
void wf_script(Page *p, int kind, uint32_t ticket, const char *text);
void wf_watch(Page *p);
// In our own world. `with` is a text that the script finds as `v`.
void wf_ours(Page *p, const char *script, const char *with);

// guard.c
// Calls back when the page may load.
void wf_guard(Page *p, Object *settings, void (*then)(Page *p, bool good));
bool wf_may_reach(Page *p, const char *address);

// paint.c
int wf_draws(Object *view, void *cairo, Page *p);
void wf_paint(Page *p);
void wf_no_paint(Page *p);

// hands.c
void wf_hold_view(Page *p);
void wf_mouse(Page *p, int kind, double x, double y, uint32_t button, uint32_t mods);
void wf_wheel(Page *p, double right, uint32_t mods);
void wf_type(Page *p, uint32_t code, uint32_t letter, uint32_t mods);
void wf_keys(Page *p, bool on);
void wf_paste(Page *p, const char *text);
void wf_hear_copies(void);

// list.c: the list of a `<select>`, drawn in the page.
int wf_lists(Object *view, Object *menu, void *event, Box *at, Page *p);
void wf_picked(Page *p, int item);
void wf_no_list(Page *p);
