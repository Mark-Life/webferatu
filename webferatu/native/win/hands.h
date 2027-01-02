// The acts of an agent, for the files that do them. As native/hands.h, with a job in place of blocks.
#pragma once
#include "job.h"
#include "../act_js.h"

enum { CLICK = 0, TWICE, HOVER, TYPE, KEYS, CHOOSE, SCROLL, WAIT, RIGHT, DRAG, FIND };
enum { DONE = 0, GONE, COVERED, OUTSIDE, NOT_READY, CANNOT, LATE, REFUSED };
enum { FREE = 0, ASKED, OFF };
enum { HAS_TEXT = 0, HAS_ELEMENT, AT_ADDRESS, IS_QUIET };
// Seconds. A page that loads gets `LOADS`; the person has to be quiet for `PERSON`; the pointer goes `LEAVES` after the last act. Within `LIMIT` each act has its answer, whatever the page does. `GLIDE`: for the way of the pointer.
static const double LOADS = 10, PERSON = 1, LEAVES = 3, AT_LEAST = 0.15, QUIET = 0.3, AT_MOST = 3, EVERY = 0.05, LOOKS = 0.25, LIMIT = 20, MENU = 0.5, GLIDE = 0.25;

typedef struct { float x, y; } Spot;

// All texts for scripts are JSON. Places are points of the page at zoom 1.
typedef struct Act {
    struct Act *next;
    Job *j;
    Slot *s;
    uint32_t ticket;
    int kind;
    Spot at;
    double a, b, began;
    // `must`: what the element said to the person, or to the agent at a place. `where`: the address that the person saw.
    char *on, *text, *must, *before;
    wchar_t *key, *address, *where;
    // The place of the page in the list of pages, by its number.
    int place;
    // `in`: its frame, by its place in `all`. `frame`: that of an element that was found before the act began.
    Frames all;
    int in;
    wchar_t *frame;
    // The last look that the agent had when it asked, and the first that the page can have.
    uint32_t read, first;
    // What the end of a drag may say when something is above it.
    char *during;
    // Of a drag. `to`: where it ends. `of`: the drag that this is the end of. `down`: the button is pressed, since `from`. `still`: nothing is brought into view now.
    struct Act *to, *of;
    Spot from;
    bool down, still;
    // `fixed`: for a place. `asks`: the person must say yes. `shut`: it opened a menu or a window. `pressed`: the page has it, so it is done; for a drag only when the button comes up at its end. `anew`: the person was asked twice, as a number had changed.
    bool fixed, asks, asked, allowed, anew, shut, pressed;
    // `unused`: nothing in the page took this key. `again`: it begins anew, as the person was asked.
    bool unused, again;
    // `over`: it has its answer.
    bool over;
    int how;
    uint32_t look;
    char *say, *after;
} Act;

enum { KNOWN = 256 };
// One act after the other.
typedef struct Hands {
    Act *all;
    Job *job;
    // `on`: the agent has the page, so a click of the person takes it. `taken`: that has happened.
    bool on, taken;
    // Since when nothing was to do. 0: there is.
    double rests, person, menu;
    // Its last right click.
    double right;
    // The looks there were at the last press.
    uint32_t changed;
    // The frames with a guard in them.
    Frames guarded;
    // Events that the page still has, of the page `turn`. `catches`: no drag of Windows can begin.
    int owed;
    uint32_t turn;
    bool catches;
    // The last key of the agent. `due`: the page has not told of it yet.
    unsigned code;
    bool due;
    double told;
    // Windows of the browser that were there before the act.
    HWND known[KNOWN];
    int known_count;
    // The last panel that was made before it.
    uint64_t newest;
    // The person clicked in another panel meanwhile: a menu may be theirs.
    bool theirs;
    // The pointer, on its way.
    bool shown, stands;
    Spot from, to;
    Rect4 box_from, box_to;
    double left;
} Hands;

static inline Hands *hands(const Act *a) { return a->s->panel->hands; }
static inline bool flag(const wchar_t *r, const wchar_t *name) { return wf_true(wf_member(r, name)); }
static inline double number(const wchar_t *r, const wchar_t *name) { return wf_number(wf_member(r, name)); }

// Each step gives false when the act has ended or begins anew.

// hands.c
bool wf_act_lives(const Act *a);
double wf_act_until(const Act *a);
bool wf_act_pause(Act *a, double seconds);
// Ends it. Always false.
bool wf_act_ends(Act *a, int how, const char *say);
// It is done. Takes `after`, the words of the page now.
bool wf_act_done(Act *a, char *after, uint32_t look);
// As the page says it in `why` and `say`. NULL: it says nothing.
bool wf_act_fails(Act *a, const wchar_t *r);
// True: the person has to say yes first. Then all of it is looked at again.
bool wf_act_asks(Act *a, const wchar_t *r, const char *as, const char *must);
void wf_press_begins(Act *a);
wchar_t *wf_in_act(Act *a, const char *js, const char *first);
// A text of an answer of the page, or its JSON. The caller frees it.
char *wf_text_of(const wchar_t *r, const wchar_t *name);
char *wf_json_of(const wchar_t *r, const wchar_t *name);

// aim.c
typedef struct { wchar_t *r; Spot at; Rect4 box; } Plan;
// The frame that has the element with this name.
bool wf_find_named(Act *a);
// Where it is, if it still is what the agent and the person meant.
bool wf_plan(Act *a, Plan *p);
void wf_pin(Slot *s, const Act *a);
bool wf_guard(Act *a, const char *id);
void wf_unguard(Job *j, Slot *s);
void wf_show(Act *a, const Plan *p);
void wf_step(Slot *s);
// The way of the pointer, and a moment.
bool wf_glide(Act *a);

// press.c
enum { LEFT_BUTTON = 1, RIGHT_BUTTON };
void wf_mouse_to(Slot *s, Spot at, bool down);
void wf_button(Slot *s, Spot at, int button, bool down, int clicks);
void wf_key(Slot *s, const wchar_t *json);
// The page answers a mouse or a key when it can. One that asks the person something does not answer until then.
bool wf_handled(Act *a, double most);
// For the page it is a click: it may open one window.
void wf_counts(Slot *s);
void wf_catch_drags(Slot *s, bool on);
bool wf_use(Act *a);
bool wf_settle(Act *a, double since);
bool wf_script(Act *a, const char *js, const char *with);
bool wf_wait_act(Act *a);

// menus.c
void wf_menus_before(Slot *s);
// True: one was open, and is being closed.
bool wf_menus_closed(Slot *s);

// keys.c
bool wf_press_key(Act *a);
// drag.c
bool wf_drag(Act *a);
void wf_drop_back(Act *a);
