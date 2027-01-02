// The engine for Windows: WebView2 in a picture tree of its own, under the picture of `ui`, which has a clear hole there.
#pragma once
#include "com.h"
#include "../scripts.h"
#include <locale.h>
#include <stdbool.h>

typedef struct { float x, y, w, h; } Rect4;
typedef struct { uint32_t n, kind; uint64_t len; double a, b, c, d; } Head;
enum { HEIGHT = 1, KEY, LINK, MESSAGE, ANSWER, STOPPED, AWAKE, LINE, PICTURE, TOUCHED, DROPPED, SAVED, SELECTED, STAYS, UNSAVED, PAGE_NOW, OPENED, CLOSED, BEGAN, SAW, PICKED, ASKS, UNASKED, FILED, DID, TAKEN, WANTS, PRESSED, FOUND, DRAWN, REDRAWN, SHOWN };
enum { CRASHED = 0, HUNG, UNGUARDED };
// What a page may reach. Each has a browser process of its own, as the guards are in its command line.
enum { ALL_OF_IT, NOT_LOCAL, NOTHING, PANELS, KINDS, BROWSERS = 2 * KINDS };

typedef struct Script { struct Script *next; wchar_t *text; uint32_t ticket; } Script;

typedef struct Window {
    struct Window *next;
    uint64_t id;
    HWND hwnd;
    void *target, *root;
    Rect4 *covers;
    uint32_t cover_count;
    bool changed;
    // By their life: under the mouse, with a button down in it, with the keys.
    uint64_t over, pressed, keys;
} Window;

typedef struct Slot {
    struct Slot *next;
    // Never used twice, so what comes late finds nothing.
    uint64_t life;
    uint64_t window;
    uint32_t n;
    Window *in;
    int kind;
    bool asked_for, went, served, ready, sized, hung, dead, seen, touched, told_drop;
    char *html;
    size_t html_len;
    void *controller, *composition, *view, *outer, *inner, *cut, *round;
    Rect4 page, part;
    float radius, zoom;
    RECT bounds;
    double scale, wide;
    bool dark;
    uint32_t ground;
    Script *waiting;
    // When it was asked for an answer, 0 if it gave one. When it last did something.
    ULONGLONG asked, active;
    // The last click or key of a person in it.
    ULONGLONG clicked;
    // Answers that the app still waits for.
    uint32_t owed;
    // What Blood has not read.
    uint32_t unread, heavy;
    // Pixels of its picture for one point, when nobody sees it. 0: it is in a window of the app.
    float room;
    // Pictures that are being taken of it. Until then it is not hidden.
    uint32_t shots;
    // What it asks the web for, if `follows`. `traffic` counts what began or ended.
    bool follows;
    // `tries`: how many browsers were asked for its page. `over`: its picture is done. `heard`: how often it said something.
    uint32_t tries, tries_at, heard;
    // The process of its browser.
    UINT32 process;
    bool over, again, shut;
    struct Load *loads;
    uint64_t traffic;
    ULONGLONG moved;
    struct Text *missing;
    uint32_t missing_count;
    // Only a panel has it. `veiled`: nothing of its page is seen, and it gets no mouse.
    struct Panel *panel;
    bool veiled;
    // What its browser could not be told, as it gave no answer.
    enum { ALL_TOLD, STAND, HIDE } owes;
} Slot;
// Pictures have browsers apart from those of the widgets: one whose page talks without end is ended, and no widget with it.
static inline int wf_browser(const Slot *s) { return s->kind + (s->room > 0 ? KINDS : 0); }

// window.c
// The maker of the picture trees.
void *wf_device(void);
Window *wf_window(uint64_t id);
// A window that is never opened, for the page that holds a browser. None in a program without a window of `ui`.
HWND wf_keeper_parent(void);
Slot *wf_slots(void);
Slot *wf_find(uint64_t window, uint32_t n);
Slot *wf_living(uint64_t life);
void wf_stand(Slot *s);
void wf_stand_again(Slot *s);
void webferatu_close(uint64_t window, uint32_t n);
// Its engine has ended. It can get a new one.
void wf_end_controller(Slot *s);
void wf_commit(Window *w);
Window *wf_window_of(uint64_t id);
// For what nobody sees.
Window *wf_room_of(uint64_t id);
// It is in the list, but no page is asked for. NULL: no memory.
Slot *wf_new_slot(Window *w, uint32_t n, int kind);
// What the app has painted behind it.
void wf_paint_ground(Slot *s);

// input.c
LRESULT CALLBACK wf_hear(HWND hwnd, UINT m, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR data);
void wf_hear_page(Slot *s);
// The keys go back to the app.
void wf_let_go(Slot *s);
// The mouse has left the page while it heard nothing.
void wf_left_unseen(Slot *s);
// Tells a shortcut of the app. False: this key is none.
bool wf_shortcut(Slot *s, UINT code, UINT scan, bool shift);
enum { AGAIN = 0x5746, WATCH };

// point.c
// The person stops to point at something, and the app hears so.
void wf_stop_pointing(Slot *s);
bool wf_points(const Slot *s);
// The same for each panel of this window. False: nobody pointed.
bool wf_escape_pointing(Window *w);
// True when the mouse is not for the page. In its points at zoom 1.
bool wf_point_mouse(Slot *s, UINT m, WPARAM wp, float x, float y);

// mark.c
void wf_stand_mark(Slot *s);
void wf_forget_mark(Slot *s);

// job.c
// The page goes: each wait ends at once from now on, so each job comes to its end before this returns.
void wf_end_jobs(Slot *s);

// runtime.c
bool wf_runtime(void);
// Begins its page when its browser is there.
void wf_environment(Slot *s);
// It does not answer: asks another one, with a folder of its own. Who comes first is taken.
void wf_environment_again(Slot *s);
void *wf_environment_now(int browser);
// Its browser can stay busy for a minute with all that a page without end asked for. So it is ended, and other pages that waited for it get a new one.
void wf_environment_leave(Slot *s);
// Nothing came. What comes still is not for it, and the next page asks for a browser again.
void wf_environment_silent(Slot *s);
// The browser of the panels runs with other arguments: asks with those.
void wf_environment_other(Slot *s);
// The next panel gets the right arguments again when no other is open.
void wf_environment_opened(void);
// Its browser process has ended, or will now.
void wf_environment_gone(int browser);
// Without a page a browser ends.
void wf_environment_rest(int browser);
// The folder of the panels, which has their stores.
bool wf_panels_folder(wchar_t *out, size_t size);
// An object for WebView2 that calls `f` while the slot lives. `a` and `b` are what WebView2 gives, `data` is ours.
typedef void (*WhenCalled)(Slot *s, void *a, void *b, uint32_t data);
void *wf_when(uint64_t life, WhenCalled f, uint32_t data);

// page.c
void wf_begin(Slot *s, void *environment);
void wf_made(Slot *s, void *result, void *composition, uint32_t data);
void wf_close_controller(void *composition);
// Asks for a page with the private profile of this life.
HRESULT wf_make(void *environment, HWND parent, uint64_t life, void *when);
void wf_end(Slot *s);
void wf_close_page(Slot *s);
void *wf_profile(Slot *s);
// Ends its page now. `keep`: its browser stays for some seconds if this was the last.
void wf_shut(Slot *s, bool keep);
void wf_used(Slot *s);
// Runs a script in the page. `waits`: for its promise, and the answer has the value.
void wf_ask(Slot *s, const wchar_t *text, bool waits, void *when);
// Asks each page in this window for an answer, and tells which gave none.
void wf_watch(Window *w);
// An event of WebView2: `object` has the method `place` that takes who wants to hear it.
void wf_listen(void *object, int place, uint64_t life, WhenCalled f);
// It does not answer, and the app hears so.
void wf_hangs(Slot *s);

// panel.c
void wf_panel_made(Slot *s);
// Its browser runs with other arguments: then it is asked for again.
bool wf_panel_turns(Slot *s, HRESULT r);
// Begins its page after a short wait, a longer one each time it was refused.
void wf_panel_later(Slot *s);
void wf_panel_stopped(Slot *s, int why);
void wf_panel_run(Slot *s, const uint8_t *script, size_t len, uint32_t ticket);
// True when its store goes with it.
bool wf_panel_ends(Slot *s);
// Until the next page is there, Chromium keeps back what we ask of this one.
bool wf_goes(Slot *s);
void wf_panel_look(Slot *s);
struct Panel *wf_new_panel(void);
void wf_free_panel(struct Panel *p);
// ask.c
// A dialog is open: the page runs no script until it has its answer.
bool wf_stands_still(Slot *s);
// stores.c
// The name of its store, and if that is only in memory. False: the store is not free yet, so the page waits.
bool wf_panel_options(Slot *s, wchar_t *profile, bool *memory);
void wf_store_left(Slot *s);

// picture.c: false when this page is over, or talks without end, and nothing of it counts any more.
bool wf_heard(Slot *s);

// profiles.c
void wf_sweep_profiles(const wchar_t *folder, bool panels);
bool wf_runs(DWORD program);

// own.c
// False when another program uses it.
bool wf_own_folder(int browser, const wchar_t *folder);
// The browser of this page ends with our program.
void wf_own_browser(Slot *s);
bool wf_owns(int browser, uint32_t process);
enum { ENDED, KILLED, SILENT_ONE };
void wf_disown(int browser, int how);

// silent.c
// False when its browser process stands still: then no call that waits for it. Takes 100 ms at most.
bool wf_answers(Slot *s);
void wf_know_process(Slot *s);
// Numbers as `0.5`, whatever language the app has set.
_locale_t wf_plain(void);
// Around a call that waits for the browser process: after 5 seconds that is ended, and the call returns.
HANDLE wf_begins_call(Slot *s);
void wf_ends_call(HANDLE clock);
#define CALL_ENDS(s, ...) do { HANDLE wf_clock = wf_begins_call(s); CALL(__VA_ARGS__); wf_ends_call(wf_clock); } while (0)
// In a second, for what a page owes.
void wf_look_again(void);

// proxy.c
// False: it still looks if there is a proxy to find, and calls `then`.
bool wf_proxy_known(void (*then)(void));
bool wf_no_proxy(void);
// Another number when the network or the settings of the proxy are not those of before.
uint32_t wf_proxy_turn(void);

// keeper.c
bool wf_keep(int browser, void *environment, HWND parent);
void wf_kept(Slot *s, void *result, void *composition, uint32_t kind);

// loads.c
void wf_follow_loads(Slot *s);
void wf_forget_loads(Slot *s);
void wf_forget_missing(Slot *s);
// It loads nothing now, and asked the web for nothing for `quiet` seconds.
bool wf_web_rests(Slot *s, double quiet);
// An event of the tools of the browser, from all its sessions.
void wf_hear_tool(Slot *s, const wchar_t *name, WhenCalled f, uint32_t data);
// It waits for an answer, or for the rest of one.
bool wf_asks(Slot *s);
// Tells the addresses without an answer.
void wf_tell_open(Slot *s);
void wf_missing(Slot *s, const char *what);

// json.c: each gives NULL for what is not there. The caller frees a text and bytes.
const wchar_t *wf_member(const wchar_t *object, const wchar_t *name);
wchar_t *wf_string(const wchar_t *value);
// The first item of a list, and the one after an item. Of `value`: only that, as JSON.
const wchar_t *wf_first(const wchar_t *list);
const wchar_t *wf_next(const wchar_t *item);
wchar_t *wf_value(const wchar_t *value);
uint8_t *wf_bytes(const wchar_t *base64, size_t *len);

// notes.c
// Takes `png`.
void wf_picture(Slot *s, double width, double height, int why, uint8_t *png, size_t len);
void wf_note(Slot *s, uint32_t kind, double a, double b, double c, double d, const char *text);
// Text and picture: it is asked for, so it is no talk of the page.
void wf_sight(Slot *s, uint32_t kind, double a, double b, double c, double d, const char *text, const uint8_t *png, size_t len);
void wf_line(Slot *s, const char *level, const char *text);
void wf_forget(uint64_t window, uint32_t n);
char *wf_narrow(const wchar_t *s);
wchar_t *wf_wide(const char *s, size_t len);
// `prefix` and then the text as a word of JavaScript, and then `suffix`.
wchar_t *wf_quoted(const wchar_t *prefix, const uint8_t *s, size_t len, const wchar_t *suffix);
