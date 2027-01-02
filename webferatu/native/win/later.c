// What this system cannot do yet: each says so, or its `open` has said it before.
#include "win.h"

void webferatu_stay(uint64_t window, uint32_t n) { (void)window; (void)n; }
void webferatu_unselect(uint64_t window, uint32_t n) { (void)window; (void)n; }
void webferatu_waits(uint64_t window, uint32_t on) { (void)window; (void)on; }

// Looking at a panel, pointing at something in it, acting in it, and looking for words, which comes as an act. What is asked gets its answer: nothing seen, nothing picked, `Cannot`.
static const char NOT_HERE[] = "webferatu: an agent cannot use a panel on Windows yet";
void webferatu_see(uint64_t window, uint32_t n, uint32_t ticket) {
    enum { SAYS_NOTHING = 2 };
    Slot *s = wf_find(window, n);
    if (!s) return;
    wf_line(s, "warn", NOT_HERE);
    wf_note(s, SAW, ticket, 0, 0, SAYS_NOTHING, NULL);
}
void webferatu_pick(uint64_t window, uint32_t n, uint32_t on) {
    Slot *s = wf_find(window, n);
    if (!s) return;
    if (on) wf_line(s, "warn", NOT_HERE);
    wf_note(s, PICKED, 0, 0, 0, 0, NULL);
}
void webferatu_act(uint64_t window, uint32_t n, uint32_t ticket, uint32_t read, uint32_t asks, uint32_t kind, float x, float y, float a, float b, const uint8_t *text, size_t len) {
    (void)read; (void)asks; (void)kind; (void)x; (void)y; (void)a; (void)b; (void)text; (void)len;
    enum { CANNOT = 5 };
    Slot *s = wf_find(window, n);
    if (s) wf_note(s, DID, ticket, CANNOT, 0, 0, "webferatu: no act and no search in a panel on Windows yet");
}
void webferatu_allow(uint64_t window, uint32_t n, uint32_t ticket, uint32_t yes) { (void)window; (void)n; (void)ticket; (void)yes; }
void webferatu_hands(uint64_t window, uint32_t n, uint32_t how) { (void)window; (void)n; (void)how; }
