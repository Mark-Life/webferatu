// What the widgets tell, until Blood reads it. And texts.
#include "win.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// A page can talk without end. What Blood has not read by then is lost, but not its last height, the answers that the app waits for, and stops.
enum { MOST = 1000, LONGEST = 1 << 20, HEAVIEST = 4 << 20 };

typedef struct Note { struct Note *next; uint64_t window, life; Head head; char *text; } Note;
static Note *first, **last = &first;

extern void blood_win_wake_ui(void);

static void unlink_note(Note **at) {
    Note *x = *at;
    *at = x->next;
    if (last == &x->next) last = at;
    Slot *s = wf_living(x->life);
    if (s) { s->unread--; s->heavy -= (uint32_t)x->head.len; }
    free(x->text);
    free(x);
}

static void put(Slot *s, uint32_t kind, double a, double b, double c, double d, const char *text) {
    size_t len = text ? strlen(text) : 0;
    Note *x = calloc(1, sizeof *x);
    if (!x) return;
    x->window = s->window; x->life = s->life;
    x->head = (Head){ s->n, kind, len, a, b, c, d };
    x->text = malloc(len + 1);
    if (x->text) memcpy(x->text, text ? text : "", len + 1); else x->head.len = 0;
    s->unread++; s->heavy += (uint32_t)x->head.len;
    *last = x; last = &x->next;
    blood_win_wake_ui();
}

// Said once for each load. It passes the limits itself.
static void drop(Slot *s) {
    if (s->told_drop) return;
    s->told_drop = true;
    put(s, LINE, 0, 0, 0, 0, "error:webferatu: the page talks faster than the app reads, so some of it was dropped");
}

void wf_note(Slot *s, uint32_t kind, double a, double b, double c, double d, const char *text) {
    // Of these only the newest counts.
    if (kind == SAVED || kind == UNSAVED || kind == HEIGHT) {
        for (Note **at = &first; *at;) {
            bool old = (*at)->life == s->life && ((*at)->head.kind == kind || (kind == SAVED && (*at)->head.kind == UNSAVED));
            if (old) unlink_note(at); else at = &(*at)->next;
        }
    }
    if (kind == ANSWER) { if (!s->owed) return; s->owed--; }
    bool talk = kind == LINE || kind == MESSAGE || kind == LINK;
    size_t len = text ? strlen(text) : 0;
    if (talk && s->unread >= MOST) { drop(s); return; }
    if (len > LONGEST) {
        if (kind == ANSWER) { b = 0; text = "the answer is longer than 1 MB"; }
        else { kind = LINE; text = "error:webferatu: a text longer than 1 MB was dropped"; }
        len = strlen(text);
    }
    if (talk && s->heavy + len > HEAVIEST) { drop(s); return; }
    put(s, kind, a, b, c, d, text);
}

void wf_line(Slot *s, const char *level, const char *text) {
    size_t size = strlen(level) + strlen(text) + 2;
    char *all = malloc(size);
    if (!all) return;
    snprintf(all, size, "%s:%s", level, text);
    wf_note(s, LINE, 0, 0, 0, 0, all);
    free(all);
}

void wf_forget(uint64_t window, uint32_t n) {
    for (Note **at = &first; *at;) if ((*at)->window == window && (*at)->head.n == n) unlink_note(at); else at = &(*at)->next;
}

static Note **first_of(uint64_t window) {
    Note **at = &first;
    while (*at && (*at)->window != window) at = &(*at)->next;
    return at;
}

uint32_t webferatu_next(uint64_t window, Head *head) {
    Note *x = *first_of(window);
    if (!x) return 0;
    *head = x->head;
    return 1;
}

void webferatu_text(uint64_t window, uint8_t *out, size_t len) {
    Note **at = first_of(window);
    if (!*at) return;
    memcpy(out, (*at)->text, len < (*at)->head.len ? len : (size_t)(*at)->head.len);
    unlink_note(at);
}

char *wf_narrow(const wchar_t *s) {
    int len = WideCharToMultiByte(CP_UTF8, 0, s ? s : L"", -1, NULL, 0, NULL, NULL);
    char *out = calloc((size_t)len + 1, 1);
    if (out) WideCharToMultiByte(CP_UTF8, 0, s ? s : L"", -1, out, len, NULL, NULL);
    return out;
}

wchar_t *wf_wide(const char *s, size_t len) {
    int size = len ? MultiByteToWideChar(CP_UTF8, 0, s, (int)len, NULL, 0) : 0;
    wchar_t *out = calloc((size_t)size + 1, sizeof *out);
    if (out && size) MultiByteToWideChar(CP_UTF8, 0, s, (int)len, out, size);
    return out;
}

wchar_t *wf_quoted(const wchar_t *prefix, const uint8_t *s, size_t len, const wchar_t *suffix) {
    wchar_t *text = wf_wide((const char *)s, len);
    wchar_t *out = text ? malloc((wcslen(prefix) + 6 * wcslen(text) + wcslen(suffix) + 3) * sizeof *out) : NULL;
    if (!out) { free(text); return NULL; }
    wcscpy(out, prefix);
    wchar_t *to = out + wcslen(out);
    *to++ = '"';
    for (const wchar_t *c = text; *c; c++) {
        if (*c < ' ' || *c == '"' || *c == '\\' || *c == '<' || *c == 0x2028 || *c == 0x2029) to += swprintf(to, 7, L"\\u%04x", *c);
        else *to++ = *c;
    }
    *to++ = '"';
    wcscpy(to, suffix);
    free(text);
    return out;
}
