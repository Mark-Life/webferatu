// What this system cannot do yet: each says so, or its `open` has said it before.
#include "panel.h"

void webferatu_stay(uint64_t window, uint32_t n) { (void)window; (void)n; }
void webferatu_unselect(uint64_t window, uint32_t n) { (void)window; (void)n; }
void webferatu_waits(uint64_t window, uint32_t on) { (void)window; (void)on; }

// Acting in a panel gets its answer: `Cannot`. Looking for words comes as an act too.
void webferatu_act(uint64_t window, uint32_t n, uint32_t ticket, uint32_t read, uint32_t asks, uint32_t kind, float x, float y, float a, float b, const uint8_t *text, size_t len) {
    (void)read; (void)asks; (void)x; (void)y; (void)b;
    enum { CANNOT = 5, FIND = 10, BETWEEN = 0x1f };
    Slot *s = wf_find(window, n);
    const uint8_t *words = kind == FIND && len ? memchr(text, BETWEEN, len) : NULL;
    if (s && s->panel && kind == FIND) wf_find_words(s, ticket, words ? (const char *)words + 1 : "", words ? len - (size_t)(words + 1 - text) : 0, a != 0);
    else if (s) wf_note(s, DID, ticket, CANNOT, 0, 0, "webferatu: no act in a panel on Windows yet");
}
void webferatu_allow(uint64_t window, uint32_t n, uint32_t ticket, uint32_t yes) { (void)window; (void)n; (void)ticket; (void)yes; }
void webferatu_hands(uint64_t window, uint32_t n, uint32_t how) { (void)window; (void)n; (void)how; }
