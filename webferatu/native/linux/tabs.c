// Panels, in the process of the app: what Blood asks of a browser page, and what one needs when the process with all of them has ended.
#define _GNU_SOURCE
#include "app.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

// Seconds until nobody answers any more.
double wf_patience = 300;
// Blood counts its pages from 1 on. Those that a page opens are counted from here.
static uint32_t opened = 0x40000000;

static char *text_of(const uint8_t *s, size_t len) {
    char *t = malloc(len + 1);
    if (t) { memcpy(t, s, len); t[len] = 0; }
    return t;
}

// The store, the browser and the address, with a zero after each.
static void browses(Slot *s) {
    Tab *t = s->tab;
    const char *all[] = { t->store ? t->store : "", t->browser ? t->browser : "", t->address ? t->address : "" };
    size_t len = 0, at = 0;
    for (int i = 0; i < 3; i++) len += strlen(all[i]) + 1;
    char *text = malloc(len);
    for (int i = 0; text && i < 3; i++) { strcpy(text + at, all[i]); at += strlen(all[i]) + 1; }
    wf_send_text(s, (Head){ 0, BROWSE, len, 0, 0, 0, 0 }, text);
    free(text);
}

static bool begins(Slot *s) {
    s->by = wf_helper(s->window, FOR_PANELS, false);
    if (!s->by) return false;
    s->tab->heard = s->tab->ran = s->tab->hung = false; s->tab->veiled = true;
    s->sized = true; s->seen = s->late = false;
    s->w = s->h = 0; s->ground = -2;
    browses(s);
    wf_place(s);
    return true;
}

static Slot *new_tab(uint64_t window, uint32_t n) {
    Slot *s = wf_new_slot(window, n);
    if (s && !(s->tab = calloc(1, sizeof *s->tab))) webferatu_close(window, n);
    else if (s) { wf_window_of(window); s->sized = true; return s; }
    return NULL;
}

uint32_t webferatu_browse(uint64_t window, uint32_t n, const uint8_t *store, size_t store_len, const uint8_t *browser, size_t browser_len, const uint8_t *address, size_t len) {
    Slot *s = wf_find(window, n) ? NULL : new_tab(window, n);
    if (!s) return 0;
    s->tab->store = text_of(store, store_len); s->tab->browser = text_of(browser, browser_len); s->tab->address = text_of(address, len);
    if (begins(s)) return 1;
    webferatu_close(window, n);
    return 0;
}

static Slot *tab(uint64_t window, uint32_t n) { Slot *s = wf_find(window, n); return s && s->tab ? s : NULL; }

static void forget_open(Tab *t, uint32_t n) {
    for (Open **at = &t->open; *at; at = &(*at)->next) if ((*at)->n == n) { Open *x = *at; *at = x->next; free(x->part); free(x); return; }
}
static void waits(Tab *t, uint32_t n, bool file, char *part) {
    Open *x = calloc(1, sizeof *x);
    if (!x) { free(part); return; }
    *x = (Open){ t->open, n, file, part };
    t->open = x;
}

// The process with the panels is gone: none of them has a page any more.
void wf_tab_lost(Slot *s, bool rests) {
    Tab *t = s->tab;
    wf_lets_go(s);
    // It ended at the moment when this one was about to begin.
    if (rests && !t->heard && !t->ran && begins(s)) return;
    static const char WHY[] = "the process with the pages has ended";
    while (t->open) {
        Open *x = t->open;
        t->open = x->next;
        if (x->part) {
            char both[4400];
            unlink(x->part);
            if (snprintf(both, sizeof both, "%s.wkdownload", x->part) < (int)sizeof both) unlink(both);
            wf_note(s, FILED, x->n, FAILED, 0, 0, WHY, sizeof WHY - 1);
        } else wf_note(s, UNASKED, x->n, 0, 0, 0, NULL, 0);
        free(x->part); free(x);
    }
    t->veiled = true; t->points = false;
    char page[4200];
    int len = snprintf(page, sizeof page, "%s\n\n", t->address);
    if (len < (int)sizeof page) wf_note(s, PAGE_NOW, 0, 0, 0, 0, page, (size_t)len);
    wf_note(s, SHOWN, 0, 0, 0, 0, NULL, 0);
    wf_note(s, STOPPED, CRASHED, 0, 0, 0, NULL, 0);
}

void wf_free_tab(Slot *s) {
    if (!s->tab) return;
    while (s->tab->open) forget_open(s->tab, s->tab->open->n);
    free(s->tab->store); free(s->tab->browser); free(s->tab->address);
    free(s->tab);
}

void wf_tab_opened(Helper *by, Head h) {
    Slot *from = wf_slots();
    while (from && (from->by != by || from->name != (uint32_t)h.a)) from = from->next;
    Slot *s = from && from->tab ? new_tab(from->window, opened++) : NULL;
    if (!s) { wf_send(&by->wire, (Head){ .n = h.n, .kind = CLOSE }, NULL, -1); return; }
    s->by = by; s->name = h.n;
    s->tab->store = strdup(from->tab->store); s->tab->browser = strdup(from->tab->browser); s->tab->address = strdup("");
    s->tab->heard = true;
    wf_note(s, OPENED, from->n, 0, 0, 0, NULL, 0);
}

void wf_tab_hears(Slot *s, Head h, const char *text) {
    Tab *t = s->tab;
    t->heard = true;
    switch (h.kind) {
        case LEFT: wf_key_left(s, h); return;
        case POINTS: t->points = h.a != 0; return;
        case TOUCHED: return;
        case SHOWN:
            t->veiled = h.a == 0;
            if (t->veiled) { Window *w = wf_window(s->window); if (w && w->keys == s->life) wf_let_go(w); }
            break;
        // For the day when the process with the panels ends: then it begins here again.
        case PAGE_NOW: {
            const char *end = memchr(text, '\n', h.len);
            char *now = end ? strndup(text, (size_t)(end - text)) : NULL;
            if (now) { free(t->address); t->address = now; }
            break;
        }
        case ASKS: waits(t, (uint32_t)h.a, h.b == SAVE, NULL); wf_tell(s, WAITS, h.a, wf_patience, 0, 0); break;
        case STOPPED: t->hung = h.a == HUNG; break;
        case AWAKE: case BEGAN: t->hung = false; break;
        case UNASKED: forget_open(t, (uint32_t)h.a); break;
        case FILED: if (h.b != RUNS) forget_open(t, (uint32_t)h.a); break;
        default: break;
    }
    if (h.kind < BUFFER) wf_note(s, h.kind, h.a, h.b, h.c, h.d, text, h.len);
}

void webferatu_go(uint64_t window, uint32_t n, uint32_t how, const uint8_t *address, size_t len) {
    Slot *s = tab(window, n);
    if (!s) return;
    if (how == LOAD) { free(s->tab->address); s->tab->address = text_of(address, len); }
    if (s->by) { wf_send_text(s, (Head){ 0, GO, len, how, 0, 0, 0 }, address); return; }
    if (how == HALT) return;
    begins(s);
}

void webferatu_reply(uint64_t window, uint32_t n, uint32_t question, uint32_t how, const uint8_t *text, size_t len) {
    Slot *s = tab(window, n);
    if (!s || !s->by) return;
    bool file = false;
    for (Open *x = s->tab->open; x; x = x->next) file = file || (x->n == question && x->file);
    forget_open(s->tab, question);
    if (how == SAY_PATHS && file) {
        char path[4200], part[4300];
        snprintf(path, sizeof path, "%.*s", (int)strnlen((const char *)text, len), text);
        const char *slash = strrchr(path, '/');
        bool fits = slash && snprintf(part, sizeof part, PART, (int)(slash - path), path, s->by->pid, question) < (int)sizeof part;
        waits(s->tab, question, true, fits ? strdup(part) : NULL);
    }
    wf_send_text(s, (Head){ 0, REPLY, len, question, how, 0, 0 }, text);
}

void webferatu_stop_file(uint64_t window, uint32_t n, uint32_t question) { Slot *s = tab(window, n); if (s) wf_tell(s, STOP_FILE, question, 0, 0, 0); }

void webferatu_see(uint64_t window, uint32_t n, uint32_t ticket) {
    Slot *s = tab(window, n);
    if (s && s->by) wf_tell(s, SEE, ticket, 0, 0, 0); else if (s) wf_note(s, SAW, ticket, 0, 0, 0, NULL, 0);
}
void webferatu_pick(uint64_t window, uint32_t n, uint32_t on) {
    Slot *s = tab(window, n);
    if (s && s->by) { s->tab->points = s->tab->points || on; wf_tell(s, PICK, on, 0, 0, 0); } else if (s) wf_note(s, PICKED, 0, 0, 0, 0, NULL, 0);
}
void webferatu_act(uint64_t window, uint32_t n, uint32_t ticket, uint32_t read, uint32_t asks, uint32_t kind, float x, float y, float a, float b, const uint8_t *text, size_t len) {
    enum { SEARCH = 10, NOT_READY = 4, NOTHING_SAID = 2, NUMBERS = 200 };
    static const char WHY[] = "there is no page";
    Slot *s = tab(window, n);
    char *all = s && s->by ? malloc(len + NUMBERS) : NULL;
    if (s && !all) wf_note(s, kind == SEARCH ? FOUND : DID, ticket, kind == SEARCH ? NOTHING_SAID : NOT_READY, 0, 0, WHY, sizeof WHY - 1);
    if (!all) return;
    size_t at = (size_t)snprintf(all, NUMBERS, "%u %u %u %u %.9g %.9g %.9g %.9g\x1f", ticket, read, asks, kind, (double)x, (double)y, (double)a, (double)b);
    memcpy(all + at, text, len);
    wf_send_text(s, (Head){ 0, ACT, at + len, 0, 0, 0, 0 }, all);
    free(all);
}
void webferatu_allow(uint64_t window, uint32_t n, uint32_t ticket, uint32_t yes) { Slot *s = tab(window, n); if (s && s->by) wf_tell(s, ALLOW, ticket, yes, 0, 0); }
void webferatu_hands(uint64_t window, uint32_t n, uint32_t how) { Slot *s = tab(window, n); if (s && s->by) wf_tell(s, HANDS, how, 0, 0, 0); }

void webferatu_forget(const uint8_t *store, size_t len) {
    Helper *h = len ? wf_helper(0, FOR_PANELS, false) : NULL;
    if (!h) return;
    wf_send(&h->wire, (Head){ 0, FORGET, len, 0, 0, 0, 0 }, store, -1);
    wf_flush(&h->wire);
}
