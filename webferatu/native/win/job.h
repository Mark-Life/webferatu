// Work that waits for a page, written from top to bottom: it stands on a stack of its own, and the loop of the app goes on beside it.
#pragma once
#include "panel.h"

typedef struct Job Job;
typedef void (*Work)(Job *j, Slot *s, void *with);
// One question to the tools of the browser. `came`: it has its answer. `json`: that, or NULL for an error.
typedef struct Call { struct Call *next; Job *job; uint32_t n; bool came; wchar_t *json; } Call;

// job.c
// Runs `f` until it waits for the first time. `with` is freed at the end. NULL: no memory, or it is over already.
bool wf_job(Slot *s, Work f, void *with);
// False: the job must end, and nothing of its slot counts any more.
bool wf_goes_on(const Job *j);
bool wf_pause(Job *j, double seconds);
// From now on each wait of this job ends at once, until `false`.
void wf_halt(Job *j, bool on);
double wf_now(void);
// Each call that was sent is waited for or forgotten before its memory goes.
void wf_send(Job *j, Call *c, const wchar_t *session, const wchar_t *name, const wchar_t *with);
// True when all have their answer before `until`.
bool wf_wait_for(Job *j, Call *all, int count, double until);
void wf_forget_call(Call *c);

// frames.c
// `up`: the frame around it, by its place in the list. `k` of `count`: its number there, or -1. The page itself is the first.
typedef struct { wchar_t *session, *id, *address, *origin; int up, k, count; } Frame;
typedef struct { Frame *all; int count; } Frames;
// The page itself, without its frames. Nobody frees it.
Frame wf_page(void);
Frames wf_frames(Job *j, Slot *s, double until);
void wf_free_frames(Frames f);
// The frame with this number among `count` in the frame `up`. -1: the tree is another one.
int wf_child(Frames f, int up, int k, int count);
// What a script gives in a frame, as JSON that the caller frees, or NULL. `first`: what it has, as `from=1,top=true`. The last one runs in the world of the page.
// As `wf_in`, but for the page it is the work of a click.
wchar_t *wf_by_click(Job *j, Slot *s, const Frame *f, const char *js, const char *first, double until);
wchar_t *wf_in(Job *j, Slot *s, const Frame *f, const char *js, const char *first, double until);
wchar_t *wf_in_page(Job *j, Slot *s, const Frame *f, const char *js, const char *first, double until);
// As `printf`, for `first`. `%ls` must be JSON. The caller frees it.
char *wf_format(const char *format, ...);
double wf_number(const wchar_t *value);
bool wf_true(const wchar_t *value);

// eyes.c
enum { LETTERS = 30000 };
// The words of the page, or NULL. `look`: 0, or the number of this look when the agent reads it. `cut`: there are more.
char *wf_words(Job *j, Slot *s, uint32_t look, bool *cut, double until);
// What stands at a point, in points of the page at zoom 1, and where. `full`: with its name, selector and words. NULL: nothing, or no answer.
wchar_t *wf_at(Job *j, Slot *s, float x, float y, bool full, Rect4 *at, Frame *in, double until);
// The picture of what its panel shows, or a part of that in points of the page at zoom 1.
uint8_t *wf_shoot(Job *j, Slot *s, const Rect4 *part, size_t *len, double until);
// Names for elements that are kept free while a page answers, and how far it used them.
uint32_t wf_take_names(Slot *s);
void wf_used_names(Slot *s, uint32_t from, const wchar_t *next);
// mark.c
// A frame around a part of the page, in its points at zoom 1, or none.
void wf_mark(Slot *s, const Rect4 *at);
// The pointer of an agent at a place, with a frame around what it uses.
void wf_ghost(Slot *s, const Rect4 *at, float x, float y);
