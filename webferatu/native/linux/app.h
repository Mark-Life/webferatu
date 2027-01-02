// In the process of the app: the places of the widgets, their pictures, and the line to the helper that has the pages.
#pragma once
#include "wire.h"
#include <sys/types.h>

typedef struct { float x, y, w, h; } Rect4;
// As `ui` has it.
typedef struct { uint32_t kind, mods; int32_t a, b; uint64_t t_ns; } HostEvent;

// A process with pages. Each window has one for its widgets. Those for pictures and the one for panels are for all windows.
enum { FOR_WIDGETS, FOR_PICTURES, FOR_PANELS };
typedef struct Helper {
    struct Helper *next;
    // The window that wakes up when it says something.
    uint64_t id;
    int kind;
    // `dark`, of one for pictures: its pages are all dark, or all light. `rests`: it ends by itself.
    bool dark, rests;
    Wire wire;
    pid_t pid;
    // When it last said something, and when it was asked for that, in ms.
    uint64_t heard, asked;
    uint64_t watch, timer_watch;
    int timer;
    // What it has in the clipboard.
    char *copied;
} Helper;

typedef struct Window {
    struct Window *next;
    uint64_t id;
    Rect4 *covers;
    uint32_t cover_count;
    // By their life: under the mouse, with a button down in it, with the keys.
    uint64_t over, pressed, keys;
    // Where the pointer is, as `ui` counts.
    int32_t x, y;
    uint32_t buttons, cursor;
    // `ui` must hear that the pointer has left, or that the keys are back.
    bool tell_left, tell_keys;
    // Shortcuts that a panel has left to the app.
    HostEvent left[64];
    int left_count;
} Window;

// What a panel waits for: an answer of the app, or the end of a file. `part`: where that is until then.
typedef struct Open { struct Open *next; uint32_t n; bool file; char *part; } Open;
typedef struct Tab {
    char *store, *browser, *address;
    Open *open;
    // `heard`: its page has begun. `ran`: it was given a script. `veiled`: nothing of it is seen, and it gets no mouse. `hung`: its page does not answer. `points`: the mouse is for who picks something in it.
    bool heard, ran, veiled, hung, points;
} Tab;

typedef struct Slot {
    struct Slot *next;
    // Never used twice, so what comes late finds nothing.
    uint64_t life;
    // On the line. A page that another one opened got it from the helper.
    uint32_t name;
    uint64_t window;
    uint32_t n;
    Helper *by;
    // Only a panel has it.
    Tab *tab;
    bool sized, dead, ended, seen, touched, told_drop, late;
    Rect4 page, part;
    float radius, zoom;
    // In pixels, and how many of them make one of the page.
    int w, h;
    double dots, scale, wide;
    // Of one for a picture: pixels for a point. Else 0.
    float fixed_scale;
    // The number of the height that Blood has read and will answer, or 0.
    uint32_t measured;
    int64_t ground;
    // The picture in the memory of the helper, and its rows in images of `ui`.
    const uint8_t *shared;
    size_t shared_room;
    uint64_t *tiles;
    int tile_count, drawn_w, drawn_h;
    uint32_t owed, unread, heavy;
} Slot;

// app.c
Window *wf_window(uint64_t id);
// The same, made when there is none.
Window *wf_window_of(uint64_t id);
Slot *wf_slots(void);
Slot *wf_living(uint64_t life);
Slot *wf_find(uint64_t window, uint32_t n);
// At the end of the list. NULL: no memory.
Slot *wf_new_slot(uint64_t window, uint32_t n);
void wf_stop_slot(Slot *s, int why);
void wf_place(Slot *s);
// A message of a helper. `text` has `h.len` bytes and then a zero or the next message.
void wf_hear(Helper *by, Head h, const char *text);
void wf_no_tiles(Slot *s);
// Nothing of it is under the mouse or has the keys.
void wf_lets_go(Slot *s);

// helpers.c
// Starts it if there is none.
Helper *wf_helper(uint64_t window, int kind, bool dark);
Helper *wf_helper_now(uint64_t window, int kind);
void wf_send_text(Slot *s, Head h, const void *text);
void wf_tell(Slot *s, uint32_t kind, double a, double b, double c, double d);
void wf_pump(uint64_t window);
// What woke `ui` is one of our lines.
bool wf_is_ours(int32_t fd);
// To wait for what they say.
struct pollfd;
int wf_lines(struct pollfd *all, int room);
// Nothing stands in it any more.
void wf_helper_rests(Helper *h);

// tabs.c
void wf_tab_hears(Slot *s, Head h, const char *text);
void wf_tab_opened(Helper *by, Head h);
void wf_tab_lost(Slot *s, bool rests);
void wf_free_tab(Slot *s);

// start.c
pid_t wf_start_helper(int line, int kind);
// `slow`: it may still have something to write.
void wf_helper_ends(pid_t pid, bool slow);

// input.c
void wf_let_go(Window *w);
void wf_key_left(Slot *s, Head h);

// notes.c
void wf_note(Slot *s, uint32_t kind, double a, double b, double c, double d, const char *text, size_t len);
// A line of ours, which passes the limits.
void wf_note_line(Slot *s, const char *text, size_t len);
void wf_forget(uint64_t window, uint32_t n);

extern void blood_linux_wake_ui(void);
extern uint64_t blood_ui_image(uint64_t host, uint64_t image, const uint8_t *rgba, uint64_t len, uint64_t w, uint64_t h);
extern uint64_t blood_ui_image_release(uint64_t host, uint64_t image);
extern uint64_t blood_ui_watch_fd(uint64_t host, int32_t fd, uint32_t kind);
extern uint64_t blood_ui_rearm_fd(uint64_t watch);
extern uint64_t blood_ui_unwatch_fd(uint64_t watch);
extern uint64_t blood_ui_window_display(uint64_t host, void *out, uint64_t count);
extern uint64_t blood_ui_set_cursor(uint64_t host, uint32_t kind);
extern uint64_t blood_ui_clipboard_read(uint64_t host, uint8_t *out, uint64_t room);
extern uint64_t blood_ui_clipboard_write(uint64_t host, const uint8_t *text, uint64_t len);
extern float blood_ui_ui_scale(uint64_t host);
// app.c, called by Blood.
void webferatu_close(uint64_t window, uint32_t n);
