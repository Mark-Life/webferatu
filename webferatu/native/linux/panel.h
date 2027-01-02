// In the helper process: a panel is a page that goes where the person leads it. Nothing of guard.c holds here.
#pragma once
#include "helper.h"
#include <sys/types.h>

// What sites keep: on disk under a name, or in memory for one panel and the windows that it opens.
typedef struct Store {
    struct Store *next;
    char *name, folder[4096];
    // `forget` makes the next one: what was signed in to in this one is gone, also what only its session knows.
    unsigned turn;
    int pages;
    bool old;
    Object *context;
    // Its place among all stores, and the process that loads for it, or 0: see nets.c.
    unsigned born;
    pid_t net;
    // That process has ended once.
    bool again;
} Store;
Store *wf_stores(void);
void wf_find_nets(void);
bool wf_net_lost(pid_t net);

typedef struct Asked Asked;
// Once for each question. `text`: what came with the answer, `len` bytes and a zero.
typedef void Then(Page *p, int how, const char *text, size_t len, void *data, uint32_t n);
typedef struct Joined { struct Joined *next; char *key; Object **all; size_t count; } Joined;
typedef struct Text { struct Text *next; char text[]; } Text;
typedef struct File File;

typedef struct Panel {
    Store *store;
    char *browser;
    // Each load of the page itself has a number: the newest, the newest that the app asked for, the newest that it gave an address for, and the last that has begun.
    uint32_t load, own, sent, begun;
    // How often this load was tried again.
    int tries;
    // `begun` before there was a page. `stays`: it asked to stay, and may. `halt`: stop as soon as it begins. `led`: the app said where to go.
    bool stays, halt, led;
    // To a place in the same page: nothing loads, so only the end of `is-loading` tells of it.
    uint32_t jump;
    // The process of the page has ended. Nothing of it is seen. The next picture is the first that is.
    bool ended, veiled, shows;
    // Its certificate waits for an answer, so for the app it still loads.
    bool doubted;
    bool child, soon;
    int trouble;
    char *lost, *why, *coming, *wanted, *told;
    // To do after the process of a page that hangs has ended.
    bool later;
    int later_how;
    char *later_to;
    // The work of a click is done: one window, or one link for the app. No questions until the page is another one, or none at all.
    bool spent, quiet, muted, gone;
    // When it was allowed to go somewhere, until that begins.
    uint64_t goes;
    // `points`: the app's mouse is for who picks something in it. `works`: an agent uses it, so nothing may open. The last key of an agent, by its time.
    // `dragging`: an agent holds the button down.
    bool points, works, dragging;
    uint32_t agent_key;
    // agent.c: what is drawn above the page, in points: nothing, a frame, or the pointer of the agent too.
    struct { int what; double x, y, w, h, at_x, at_y; } marks;
    // When the last no came, and if a frame was told that it may not ask.
    uint64_t refuses;
    bool frames;
    // Who can ask: the site of the page that is there. Empty when that is not sure.
    char *site;
    Asked *asked;
    Joined *joined;
    Text *refused;
    File *files;
    // Keys as the app sent them, by the time that we gave them.
    struct { uint32_t time; double a, b, c; } given[64];
    unsigned keys;
} Panel;

// panel.c
void wf_browse(Page *p, const char *store, const char *browser, const char *address);
void wf_go(Page *p, int how, const char *to);
// The address, the title and how it loads have changed.
void wf_changed(Page *p);
void wf_fails(Page *p, int trouble, const char *address, const char *why);
enum { NO_SERVER = 1, NO_NAME, OFFLINE, TOO_LATE, BAD_CERTIFICATE, NOT_SECURE, BAD_ADDRESS, NO_PAGE, HALTED, OTHER };
bool wf_by_person(Page *p);
void wf_closes(Page *p);
// It can answer us: no dialog stands in any page, which may have the same process.
bool wf_can_answer(Page *p);
// Before the picture of a panel is told, and after it.
void wf_first_seen(Page *p);
// Of the address, for a person: the scheme, the name and the port.
char *wf_site(const char *address);
const char *wf_address(Page *p);
// In front of the text of each dialog that a page or a frame of its own site opens. The others do not know it.
#define WF_KEY 32
const char *wf_dialog_key(void);
// Ends the question with this `data` as if nobody had answered.
void wf_unask_for(Page *p, void *data);

// Of the pages that share its scripts the one with this address, or this one.
Page *wf_speaker(Page *p, const char *address);
// Nobody can see it: it has failed or ended.
bool wf_is_hidden(Page *p);
void wf_renew(Page *p);
void wf_hear_panel(Page *p);
void wf_free_panel(Page *p);

// The place among those where the page was.
void *wf_here(Page *p);
bool wf_loads_now(Page *p);

// reach.c: the doors of our script in each frame.
void wf_open_doors(Object *manager);
// A script for the page itself: where React keeps the line of an element.
char *wf_source_script(void);

// agent.c: who sees, points at and uses a page. Most of it is in agent/*.js. `what`: of `heard` there.
void wf_agent(Page *p, const char *what, double a, double b, double c);
void wf_agent_acts(Page *p, const char *text);
void wf_agent_tells(const char *what, const char *a, const char *b, const char *c);
// A message of the app, before the page has it. True: it was not for the page.
bool wf_agent_hears(Page *p, Head h);

void wf_hear_finds(Page *p);

// marks.c
void wf_draw_marks(Page *p, void *cairo);
void wf_mark(Page *p, int what, const double *numbers);

// make.c. `by`: the view that opens this one.
void wf_build(Page *p, Object *by);
void wf_take_down(Page *p);

// ask.c
void wf_ask(Page *p, int kind, uint32_t flags, double size, const char *const *words, int count, Then *then, void *data);
void wf_reply(Page *p, uint32_t n, int how, const char *text, size_t len);
void wf_waits(Page *p, uint32_t n, double seconds);
void wf_unask(Page *p, int first, int last);
// The app sends the page away. What it asked is over, and it may not stop that with one more question.
void wf_goes_away(Page *p, bool stops);
void wf_listens_again(Page *p);
void wf_hear_questions(Page *p);
// All of it is no.
void wf_ends_asking(Page *p);
bool wf_stands_still(Page *p);

// saves.c
bool wf_takes_file(Page *p);
void wf_hear_files(Object *context);
void wf_stop_file(Page *p, uint32_t n);
void wf_end_files(Page *p);
int wf_old_umask(void);

// stores.c. NULL: it cannot be kept, and `why` says it.
Store *wf_store(const char *name, char *why, size_t room);
Store *wf_same_store(Store *s);
// The one that a page should have now: another one after `forget`.
Store *wf_newer(Store *s);
void wf_leave_store(Store *s);
void wf_forget_store(const char *name);
// Until this process ends.
void wf_hold_stores(void);
// A store with a name was open, so this process knows sign-ins that are on no disk.
bool wf_keeps_signs(void);
