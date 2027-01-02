// What the widgets tell, until Blood reads it. And texts.
#include "app.h"
#include <stdlib.h>
#include <string.h>

// A page can talk without end. What Blood has not read by then is lost, but not its last height, the answers that the app waits for, and stops.
enum { MOST = 1000, LONGEST = 1 << 20, HEAVIEST = 4 << 20 };

typedef struct Note { struct Note *next; uint64_t window, life; Head head; char *text; } Note;
static Note *first, **last = &first;

static void unlink_note(Note **at) {
    Note *x = *at;
    *at = x->next;
    if (last == &x->next) last = at;
    Slot *s = wf_living(x->life);
    if (s) { s->unread--; s->heavy -= (uint32_t)x->head.len; }
    free(x->text);
    free(x);
}

static void put(Slot *s, uint32_t kind, double a, double b, double c, double d, const char *text, size_t len) {
    Note *x = calloc(1, sizeof *x);
    if (!x) return;
    x->window = s->window; x->life = s->life;
    x->head = (Head){ s->n, kind, len, a, b, c, d };
    x->text = malloc(len + 1);
    if (x->text && len) memcpy(x->text, text, len);
    if (!x->text) x->head.len = 0;
    s->unread++; s->heavy += (uint32_t)x->head.len;
    *last = x; last = &x->next;
    blood_linux_wake_ui();
}

void wf_note_line(Slot *s, const char *text, size_t len) { put(s, LINE, 0, 0, 0, 0, text, len); }

// Said once for each load.
static void drop(Slot *s) {
    if (s->told_drop) return;
    s->told_drop = true;
    static const char WHAT[] = "error:webferatu: the page talks faster than the app reads, so some of it was dropped";
    wf_note_line(s, WHAT, sizeof WHAT - 1);
}

void wf_note(Slot *s, uint32_t kind, double a, double b, double c, double d, const char *text, size_t len) {
    // Of these only the newest counts.
    if (kind == SAVED || kind == UNSAVED || kind == HEIGHT || kind == DRAWN || kind == REDRAWN || kind == PAGE_NOW) {
        for (Note **at = &first; *at;) {
            bool old = (*at)->life == s->life && ((*at)->head.kind == kind || (kind == SAVED && (*at)->head.kind == UNSAVED));
            if (old) unlink_note(at); else at = &(*at)->next;
        }
    }
    if (kind == ANSWER) { if (!s->owed) return; s->owed--; }
    bool talk = kind == LINE || kind == MESSAGE || kind == LINK;
    if (talk && s->unread >= MOST) { drop(s); return; }
    if (len > LONGEST && kind != PICTURE && kind != SAW && kind != PICKED) {
        if (kind == ANSWER) { b = 0; text = "the answer is longer than 1 MB"; }
        else { kind = LINE; text = "error:webferatu: a text longer than 1 MB was dropped"; }
        len = strlen(text);
    }
    if (talk && s->heavy + len > HEAVIEST) { drop(s); return; }
    put(s, kind, a, b, c, d, text, len);
}

void wf_forget(uint64_t window, uint32_t n) {
    for (Note **at = &first; *at;) if ((*at)->window == window && (*at)->head.n == n) unlink_note(at); else at = &(*at)->next;
}

static Note **first_of(uint64_t window) {
    Note **at = &first;
    while (*at && (*at)->window != window) at = &(*at)->next;
    return at;
}

// Blood answers a height with a size before it asks for the next note.
static void tell_measured(void) {
    for (Slot *s = wf_slots(); s; s = s->next) if (s->measured) { wf_tell(s, MEASURED, s->measured, 0, 0, 0); s->measured = 0; }
}

uint32_t webferatu_next(uint64_t window, Head *head) {
    tell_measured();
    // While no window of `ui` is open nobody else listens for them.
    if (!*first_of(window)) wf_pump(window);
    Note *x = *first_of(window);
    if (!x) return 0;
    *head = x->head;
    return 1;
}

void webferatu_text(uint64_t window, uint8_t *out, size_t len) {
    Note **at = first_of(window);
    if (!*at) return;
    Slot *s = (*at)->head.kind == HEIGHT ? wf_living((*at)->life) : NULL;
    if (s && s->fixed_scale > 0) s->measured = (uint32_t)(*at)->head.c;
    memcpy(out, (*at)->text, len < (*at)->head.len ? len : (size_t)(*at)->head.len);
    unlink_note(at);
}
