// An agent presses keys in a page. None of them goes on to the app or to Windows.
#include "hands.h"
#include <stdio.h>
#include <stdlib.h>

enum { WITH_ALT = 1, WITH_CONTROL = 2, WITH_SHIFT = 8 };
static const struct { const wchar_t *name; unsigned code; const wchar_t *text; } NAMED[] = {
    { L"ArrowDown", VK_DOWN }, { L"ArrowLeft", VK_LEFT }, { L"ArrowRight", VK_RIGHT }, { L"ArrowUp", VK_UP }, { L"Backspace", VK_BACK }, { L"Delete", VK_DELETE }, { L"End", VK_END }, { L"Enter", VK_RETURN, L"\\r" }, { L"Escape", VK_ESCAPE }, { L"Home", VK_HOME },
    { L"PageDown", VK_NEXT }, { L"PageUp", VK_PRIOR }, { L"Space", VK_SPACE, L" " }, { L"Tab", VK_TAB },
};
// By their place on a keyboard, each with the code of its key and its name.
static const struct { wchar_t sign; unsigned code; const wchar_t *name; } SIGNS[] = {
    { '`', VK_OEM_3, L"Backquote" }, { '-', VK_OEM_MINUS, L"Minus" }, { '=', VK_OEM_PLUS, L"Equal" }, { '[', VK_OEM_4, L"BracketLeft" }, { ']', VK_OEM_6, L"BracketRight" }, { '\\', VK_OEM_5, L"Backslash" },
    { ';', VK_OEM_1, L"Semicolon" }, { '\'', VK_OEM_7, L"Quote" }, { ',', VK_OEM_COMMA, L"Comma" }, { '.', VK_OEM_PERIOD, L"Period" }, { '/', VK_OEM_2, L"Slash" },
};
enum { NAMES = sizeof NAMED / sizeof *NAMED, SIGN_COUNT = sizeof SIGNS / sizeof *SIGNS };

typedef struct { unsigned code; int with; wchar_t key[16], place[16]; const wchar_t *text; bool letter; } Key;

static bool letter_of(wchar_t c, Key *k) {
    if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    k->letter = true; k->key[0] = c; k->key[1] = 0;
    if (c >= 'a' && c <= 'z') { k->code = (unsigned)c - 'a' + 'A'; swprintf(k->place, 16, L"Key%c", (int)k->code); return true; }
    if (c >= '0' && c <= '9') { k->code = (unsigned)c; swprintf(k->place, 16, L"Digit%c", (int)c); return true; }
    for (int i = 0; i < SIGN_COUNT; i++) if (SIGNS[i].sign == c) { k->code = SIGNS[i].code; wcscpy(k->place, SIGNS[i].name); return true; }
    return k->letter = false;
}

// `Command+Shift+K`. What is wrong with it, or NULL. Command is the key Control here, as sites have it for Windows.
static const char *read_key(const wchar_t *text, Key *k) {
    static const struct { const wchar_t *name; int bit, flag; } WITH[] = { { L"Command", WITH_CONTROL, 1 }, { L"Control", WITH_CONTROL, 2 }, { L"Option", WITH_ALT, 4 }, { L"Shift", WITH_SHIFT, 8 } };
    int seen = 0;
    bool wrong = false;
    for (const wchar_t *plus; (plus = wcschr(text, '+')); text = plus + 1) {
        int i = 0;
        size_t len = (size_t)(plus - text);
        while (i < 4 && !(wcslen(WITH[i].name) == len && !wcsncmp(WITH[i].name, text, len))) i++;
        if (i == 4 || seen & WITH[i].flag) { wrong = true; continue; }
        seen |= WITH[i].flag; k->with |= WITH[i].bit;
    }
    bool known = false;
    for (int i = 0; i < NAMES && !known; i++) if (!wcscmp(text, NAMED[i].name)) { known = true; k->code = NAMED[i].code; k->text = NAMED[i].text; wcscpy(k->place, NAMED[i].name); wcscpy(k->key, k->code == VK_SPACE ? L" " : NAMED[i].name); }
    if (!known) known = wcslen(text) == 1 && letter_of(*text, k);
    bool control = k->with & WITH_CONTROL;
    bool clipboard = (k->letter && control && wcschr(L"cxv", *k->key)) || (k->code == VK_DELETE && k->with & WITH_SHIFT);
    if (!wrong && known && clipboard) return "copy, cut and paste would use the clipboard of the person: use Type";
    if (!wrong && known && k->letter && k->with && !control) return "this only writes: use Type";
    if (!wrong && known && (!k->letter || control)) return NULL;
    return "keys: ArrowDown, ArrowLeft, ArrowRight, ArrowUp, Backspace, Delete, End, Enter, Escape, Home, PageDown, PageUp, Space, Tab, also with Command, Control, Option and Shift, as Shift+Tab. Letters, digits and signs only with Command or Control, as Command+K";
}

// What has the focus, also in a frame. NULL: the act has ended.
static wchar_t *focus(Act *a, const Key *k, bool again) {
    for (a->in = 0; wf_act_lives(a);) {
        wchar_t *key = wf_json(k->key);
        char *name = key ? wf_narrow(key) : NULL, *first = wf_format("from=0,key=%s,again=%s,strayed=%s,must=%s", name ? name : "''", again ? "true" : "false", a->s->panel->strayed ? "true" : "false", a->must ? a->must : "null");
        wchar_t *r = wf_in_act(a, FOCUS_JS, first);
        free(key); free(name); free(first);
        if (!r || wf_member(r, L"why") || !wf_act_lives(a)) { wf_act_fails(a, r); free(r); return NULL; }
        const wchar_t *inner = wf_member(r, L"inner");
        if (!inner) return r;
        int next = wf_child(a->all, a->in, (int)wf_number(inner), (int)number(r, L"count"));
        free(r);
        if (next < 0) { wf_act_ends(a, CANNOT, "the frame that has the focus cannot be found"); return NULL; }
        a->in = next;
    }
    return NULL;
}

static bool may(Act *a, const Key *k, bool again) {
    wchar_t *r = focus(a, k, again);
    if (!r) return false;
    if (flag(r, L"digits") && a->allowed && !a->anew) { a->anew = true; a->asked = a->allowed = false; free(a->must); a->must = NULL; }
    char *as = wf_text_of(r, L"as"), *must = wf_json_of(r, L"must");
    bool no = wf_act_asks(a, r, as, must);
    free(as); free(must); free(r);
    return !no;
}

static void send_key(Slot *s, const Key *k, bool down) {
    wchar_t json[500], name[40];
    const wchar_t *text = k->text && !(k->with & (WITH_CONTROL | WITH_ALT)) ? k->text : NULL;
    bool upper = k->letter && k->with & WITH_SHIFT && *k->key >= 'a' && *k->key <= 'z';
    swprintf(name, 40, *k->key == '\\' || *k->key == '"' ? L"\\%ls" : L"%ls", k->key);
    if (upper) name[0] -= 'a' - 'A';
    swprintf(json, 500, L"{\"type\":\"%ls\",\"modifiers\":%d,\"windowsVirtualKeyCode\":%u,\"nativeVirtualKeyCode\":%u,\"key\":\"%ls\",\"code\":\"%ls\"%ls%ls%ls}",
        !down ? L"keyUp" : text ? L"keyDown" : L"rawKeyDown", k->with, k->code, k->code, name, k->place, text && down ? L",\"text\":\"" : L"", text && down ? text : L"", text && down ? L"\"" : L"");
    wf_key(s, json);
}

// A key goes to what has the focus, so that must be no field that opens a menu with it.
bool wf_press_key(Act *a) {
    Key k = { 0 };
    const char *wrong = read_key(a->key ? a->key : L"", &k);
    Hands *h = hands(a);
    if (wrong) return wf_act_ends(a, CANNOT, wrong);
    if (!may(a, &k, a->asked) || !wf_guard(a, "''") || !may(a, &k, true)) return false;
    wf_counts(a->s);
    wf_press_begins(a);
    h->code = k.code; h->due = true;
    send_key(a->s, &k, true);
    send_key(a->s, &k, false);
    return wf_handled(a, AT_MOST) && wf_settle(a, wf_now());
}

// The page tells of each key that begins in it, and of each that it left. The browser selects all by itself.
bool wf_agent_key(Slot *s, unsigned code, bool down) {
    enum { A_MOMENT = 1 };
    Hands *h = s->panel->hands;
    if (!h) return false;
    if (down) {
        bool ours = h->due && code == h->code;
        h->due = false;
        if (ours) h->told = wf_now(); else h->code = 0;
        return ours;
    }
    bool ours = code == h->code && wf_now() - h->told < A_MOMENT;
    bool plain = code >= '0' && code != 'A' && (code <= 'Z' || code >= VK_OEM_1);
    if (ours && plain && h->all && h->all->kind == KEYS) h->all->unused = true;
    return ours;
}
