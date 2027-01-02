// In the process of the app: the places of the widgets, their pictures, and the line to the helper that has the pages.
#pragma once
#include "wire.h"
#include <sys/types.h>

typedef struct { float x, y, w, h; } Rect4;
// As `ui` has it.
typedef struct { uint32_t kind, mods; int32_t a, b; uint64_t t_ns; } HostEvent;

typedef struct Window {
    struct Window *next;
    uint64_t id;
    Wire wire;
    pid_t pid;
    // Its pages are only for pictures, all light or all dark: that is one for a helper.
    bool for_pictures, dark;
    // When the helper last said something, and when it was asked for that, in ms.
    uint64_t heard, asked;
    uint64_t watch, timer_watch;
    int timer;
    Rect4 *covers;
    uint32_t cover_count;
    // By their life: under the mouse, with a button down in it, with the keys.
    uint64_t over, pressed, keys;
    // Where the pointer is, as `ui` counts.
    int32_t x, y;
    uint32_t buttons, cursor;
    // What the helper has in the clipboard.
    char *copied;
    // `ui` must hear that the pointer has left, or that the keys are back.
    bool tell_left, tell_keys;
} Window;

typedef struct Slot {
    struct Slot *next;
    // Never used twice, so what comes late finds nothing. Also its name on the line.
    uint64_t life;
    uint64_t window;
    uint32_t n;
    Window *in;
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
Slot *wf_slots(void);
Slot *wf_living(uint64_t life);
void wf_tell(Slot *s, uint32_t kind, double a, double b, double c, double d);
void wf_pump(Window *w);

void wf_pump_pictures(void);
Window *wf_windows(void);
void wf_send_text(Slot *s, Head h, const void *text);

// start.c
pid_t wf_start_helper(int line, bool for_pictures);
void wf_helper_ends(pid_t pid);

// input.c
void wf_let_go(Window *w);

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
