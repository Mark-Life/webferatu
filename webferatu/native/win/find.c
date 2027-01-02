// The person looks for words in a page, and in each of its frames.
#include "job.h"
#include <math.h>
#include <stdlib.h>

static const double ANSWERS = 5;
enum { FOUND_NO = 0, FOUND_YES, NOT_SAID };
// Where a search begins: at the edge of the frame, behind what is marked, or at the start of that, as a longer word can stand there too.
enum { AT_EDGE = 0, BEHIND, THERE };
static const char FIND_JS[] =
    "const s=getSelection();if(from===0)s.removeAllRanges();else if(from===2&&s.rangeCount){if(back)s.collapseToEnd();else s.collapseToStart()}"
    "return window.find(words,false,back,false,false,false,false)";

typedef struct { uint32_t ticket; bool back; wchar_t words[]; } Ask;

static const char *why_not(Slot *s) {
    Panel *p = s->panel;
    if (wf_stands_still(s)) return "the page waits for an answer to its question";
    return p->trouble || s->veiled || s->hung || !p->alive || !(p->here || p->child) ? "there is no page" : NULL;
}

static int find_in(Job *j, Slot *s, const Frame *f, const char *words, int from, bool back, double until) {
    char *first = wf_format("words=%s,from=%d,back=%s", words, from, back ? "true" : "false");
    wchar_t *r = first ? wf_in(j, s, f, FIND_JS, first, until) : NULL;
    int out = !r ? NOT_SAID : wf_true(r) ? FOUND_YES : FOUND_NO;
    free(r); free(first);
    return out;
}

static void unmark(Job *j, Slot *s, Frames all, int but, double until) {
    for (int i = 0; i < all.count && wf_goes_on(j); i++) if (i != but) free(wf_in(j, s, &all.all[i], "getSelection().removeAllRanges()", "", until));
}

static int frame_of(Frames all, const wchar_t *id) {
    for (int i = 0; id && i < all.count; i++) if (all.all[i].id && !wcscmp(all.all[i].id, id)) return i;
    return 0;
}

static int search(Job *j, Slot *s, const Ask *a, double until) {
    Panel *p = s->panel;
    Frames all = wf_frames(j, s, until);
    wchar_t *quoted = wf_json(a->words);
    char *words = quoted ? wf_narrow(quoted) : NULL;
    bool same = p->looked_for && !wcscmp(p->looked_for, a->words);
    int first = frame_of(all, p->found_in), out = all.count && words ? FOUND_NO : NOT_SAID;
    for (int k = 0; out == FOUND_NO && k <= all.count && wf_goes_on(j); k++) {
        int i = (first + (a->back ? all.count - k % all.count : k)) % all.count;
        int how = find_in(j, s, &all.all[i], words, k ? AT_EDGE : same ? BEHIND : THERE, a->back, until);
        // Only the page itself must answer.
        out = how == NOT_SAID && i ? FOUND_NO : how;
        if (out != FOUND_YES || !wf_goes_on(j)) continue;
        free(p->found_in);
        p->found_in = wf_copy(all.all[i].id);
        unmark(j, s, all, i, until);
    }
    if (wf_goes_on(j)) { free(p->looked_for); p->looked_for = wf_copy(a->words); }
    free(words); free(quoted);
    wf_free_frames(all);
    return out;
}

static void forget_words(Slot *s) {
    free(s->panel->looked_for); free(s->panel->found_in);
    s->panel->looked_for = s->panel->found_in = NULL;
}
void wf_forget_search(Slot *s) { s->panel->sought = s->panel->strayed = false; forget_words(s); }

static void find(Job *j, Slot *s, void *with) {
    const Ask *a = with;
    Panel *p = s->panel;
    double until = wf_now() + ANSWERS;
    // One after the other, in the order of the person.
    while (p->searches && wf_now() < until) if (!wf_pause(j, 0.01)) return;
    const char *why = why_not(s);
    int how = why ? NOT_SAID : FOUND_NO;
    p->searches++;
    if (!why && *a->words) { p->sought = p->strayed = true; how = search(j, s, a, until); }
    else if (!why) {
        p->strayed = p->sought;
        if (p->sought) { Frames all = wf_frames(j, s, until); unmark(j, s, all, -1, until); wf_free_frames(all); }
        if (wf_goes_on(j)) forget_words(s);
    }
    p->searches--;
    if (wf_goes_on(j)) wf_note(s, FOUND, a->ticket, how, 0, 0, how != NOT_SAID ? NULL : why ? why : "the page does not answer");
}

void wf_find_words(Slot *s, uint32_t ticket, const char *words, size_t len, bool back) {
    wchar_t *w = wf_wide(words, len);
    Ask *a = w ? calloc(1, sizeof *a + (wcslen(w) + 1) * sizeof *w) : NULL;
    if (a) { a->ticket = ticket; a->back = back; wcscpy(a->words, w); }
    free(w);
    if (!a || !wf_job(s, find, a)) wf_note(s, FOUND, ticket, NOT_SAID, 0, 0, "the page does not answer");
}
