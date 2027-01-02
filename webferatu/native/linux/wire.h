// What the app and its helper process say to each other. The helper is the same program, started again: it has GTK and WebKit in it, the app has not.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct { uint32_t n, kind; uint64_t len; double a, b, c, d; } Head;
// From the helper: what Blood reads, and below 100 what only app.c reads.
enum { HEIGHT = 1, KEY, LINK, MESSAGE, ANSWER, STOPPED, AWAKE, LINE, PICTURE, TOUCHED, DROPPED, SAVED, SELECTED, STAYS, UNSAVED, PAGE_NOW, OPENED, CLOSED, BEGAN, SAW, PICKED, ASKS, UNASKED, FILED, DID, TAKEN_OVER, WANTS, PRESSED, FOUND, DRAWN, REDRAWN, SHOWN };
// `BUFFER`: a file descriptor comes with it. `PAINTED`: `a` and `b` pixels in it are new, in the rows from `c` to `d`. `LEAVES`: Tab went past the end. `COPIED`: a text for the clipboard, with `a` only for when the helper ends, as it has it there itself. Without a text: forget that. `LEFT`: a key that a panel did not take, as it was in `TYPE`. `SHOT`: a picture of `a` x `b` points as PNG, and why it was taken then. `ENDS_ITSELF`: the helper of the panels has nothing more to do and ends, so it takes no new page. `POINTS`: the person points at something in a panel, or not any more.
enum { BUFFER = 64, PAINTED, CURSOR, LEAVES, COPIED, GO_ON, SHOT, LEFT, ENDS_ITSELF, POINTS };
enum { CRASHED = 0, HUNG, UNGUARDED, NO_ENGINE };
// To the helper. `END` is a `CLOSE` with an answer: `DROPPED`, after all that the page said before. `PING`: is answered with `GO_ON`, as all is. `MEASURED`: the app has read the height with this number, and a new size came before.
// For a panel: `BROWSE` has the store, the name of the browser and the address, with a zero after each. `WAITS`: how many seconds a question may wait for its answer. `STAND` has in `d` how many pixels make a point, or 0 for one that is not seen. `ACT`: all its numbers, then on what and the text, with `\x1f` between.
enum { OPEN = 1, CLOSE, STAND, STYLE, TELL, RUN, GROUND, MOVE, PRESS, RELEASE, LEAVE, WHEEL, TYPE, KEYS, TAKEN, PASTE, END, SHOOT, PING, MEASURED, BROWSE, GO, REPLY, STOP_FILE, FORGET, WAITS, SEE, PICK, ACT, ALLOW, HANDS };
// How to `GO`. How to `REPLY`. What a page asks. How a file is.
enum { LOAD = 0, BACK, FORWARD, RELOAD, HALT };
enum { SAY_NO = 0, SAY_YES, SAY_TEXT, SAY_PATHS, SAY_LOGIN, SAY_ENOUGH };
enum { ALERT = 0, CONFIRM, PROMPT, LEAVE_PAGE, FILES, SAVE, SIGN_IN, CERTIFICATE, CAPTURE, WHERE };
enum { RUNS = 0, DONE, FAILED, CUT_OFF };
// Bits of `OPEN.a`.
enum { NETWORK = 1, LOCALHOST = 2, DARK = 4, FOR_PICTURE = 8 };
enum { TILE = 256, SOCKET = 3, FIRST = 480 };
#define HELPER "WEBFERATU_HELPER"
// The name of the program as it was when it started: an update can put another file in its place.
#define PROGRAM "WEBFERATU_PROGRAM"
// Its value for a helper whose pages nobody sees, and for the one with the panels.
#define PICTURES "pictures"
#define TABS "panels"
// The part of a file that still loads: in the folder where the file will be. By the helper and the question.
#define PART "%.*s/.webferatu-%d-%u"

// A file on its way: it goes with the byte `at` of `out`.
typedef struct { int fd; size_t at; } Gift;
// One end of the line between the two. Nothing in it waits: what cannot go now goes later. `out` has gone up to `out_at`.
typedef struct { int fd; uint8_t *out, *in; size_t out_at, out_len, out_room, in_len, in_room; int fds[16], fd_count; Gift *gifts; size_t gift_count, gift_room; bool over; } Wire;
void wf_send(Wire *w, Head h, const void *text, int fd);
bool wf_flush(Wire *w);
// Reads what is there, at most about `most` bytes.
void wf_receive(Wire *w, size_t most);
// The first message, until `wf_done`.
bool wf_first(Wire *w, Head *h, const char **text, size_t *at);
void wf_done(Wire *w, size_t at);
int wf_take_fd(Wire *w);

// helper.c: never comes back.
_Noreturn void wf_help(void);
