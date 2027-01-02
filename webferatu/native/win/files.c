// Files for a page. The browser opens no window for them: it tells which field wants some, and the app gives them.
#include "panel.h"
#include <stdio.h>
#include <stdlib.h>

enum { MANY = 1, FOLDERS = 2 };
struct Chooser { Chooser *next; uint32_t id, flags; unsigned node; wchar_t *session, *field; };
static uint32_t choosers;

static Chooser *find(Slot *s, uint32_t id) { Chooser *c = s->panel->choosers; while (c && c->id != id) c = c->next; return c; }

static void forget(Slot *s, uint32_t id) {
    for (Chooser **at = &s->panel->choosers; *at; at = &(*at)->next) {
        Chooser *c = *at;
        if (c->id != id) continue;
        *at = c->next;
        free(c->session); free(c->field); free(c);
        return;
    }
}
void wf_forget_choosers(Slot *s) { while (s->panel->choosers) forget(s, s->panel->choosers->id); }

static wchar_t *in_result(void *result, void *json, const wchar_t *object, const wchar_t *name) {
    const wchar_t *at = SUCCEEDED((HRESULT)(intptr_t)result) && json ? wf_member(json, object) : NULL;
    return wf_string(at ? wf_member(at, name) : NULL);
}

// A page that gets nothing hears `cancel`, as in a browser.
static void gives_nothing(Slot *s, Chooser *c) {
    wchar_t *field = wf_json(c->field), *all = field ? wf_join(L"{\"objectId\":", field, L",\"functionDeclaration\":\"function(){this.dispatchEvent(new Event('cancel',{bubbles:true}))}\"}", NULL) : NULL;
    if (all) wf_tool(s, c->session, L"Runtime.callFunctionOn", all, NULL, 0);
    free(field); free(all);
}

static bool cuts(wchar_t c) { return c == '\\' || c == '/'; }
bool wf_absolute(const wchar_t *path) { return (iswalpha(path[0]) && path[1] == ':' && cuts(path[2])) || (cuts(path[0]) && cuts(path[1])); }

static wchar_t *as_json(Slot *s, const wchar_t *given, bool folders) {
    wchar_t *path = wf_copy(given);
    for (wchar_t *c = path; c && *c; c++) if (*c == '/') *c = '\\';
    DWORD what = path && wf_absolute(path) ? GetFileAttributesW(path) : INVALID_FILE_ATTRIBUTES;
    bool good = what != INVALID_FILE_ATTRIBUTES && (folders || !(what & FILE_ATTRIBUTE_DIRECTORY));
    wchar_t *out = good ? wf_json(path) : NULL;
    if (!good) {
        wchar_t *line = wf_join(L"webferatu: no such file for the page: ", given, NULL);
        char *text = line ? wf_narrow(line) : NULL;
        if (text) wf_line(s, "warn", text);
        free(text); free(line);
    }
    free(path);
    return out;
}

static void chosen(Slot *s, Question *q, int how, wchar_t *const *with, int count) {
    Chooser *c = find(s, q->data);
    if (!c) return;
    wchar_t *all = NULL;
    for (int i = 0; how == SAY_PATHS && i < count && (!all || c->flags & MANY); i++) {
        wchar_t *one = as_json(s, with[i], c->flags & FOLDERS), *more = one ? wf_join(all ? all : L"", all ? L"," : L"", one, NULL) : NULL;
        if (more) { free(all); all = more; }
        free(one);
    }
    wchar_t *field = all ? wf_json(c->field) : NULL, *words = field ? wf_join(L"{\"files\":[", all, L"],\"objectId\":", field, L"}", NULL) : NULL;
    if (words) wf_tool(s, c->session, L"DOM.setFileInputFiles", words, NULL, 0); else gives_nothing(s, c);
    free(words); free(field); free(all);
    forget(s, q->data);
}

static void known(Slot *s, void *result, void *json, uint32_t id) {
    Chooser *c = find(s, id);
    wchar_t *text = in_result(result, json, L"result", L"value");
    if (!c || !text || wcslen(text) < 3) { free(text); forget(s, id); return; }
    c->flags = (text[0] == '1' ? MANY : 0) | (text[1] == '1' ? FOLDERS : 0);
    Question *q = wf_new_question(FILES, c->flags, NULL, 0);
    wchar_t *site = wf_site(text + 3), *who = site ? wf_who(s, site, text[2] == '1') : NULL;
    const wchar_t *words[] = { who ? who : L"" };
    if (q) { q->data = id; q->then = chosen; wf_question(s, q, 0, words, 1); } else forget(s, id);
    free(text); free(site); free(who);
}

static void resolved(Slot *s, void *result, void *json, uint32_t id) {
    Chooser *c = find(s, id);
    wchar_t *field = in_result(result, json, L"object", L"objectId"), *word = field ? wf_json(field) : NULL;
    wchar_t *all = word ? wf_join(L"{\"returnByValue\":true,\"objectId\":", word, L",\"functionDeclaration\":\"function(){return ''+ +this.multiple+ +!!this.webkitdirectory+ +(self!==top)+origin}\"}", NULL) : NULL;
    if (c && all) { c->field = field; field = NULL; wf_tool(s, c->session, L"Runtime.callFunctionOn", all, known, id); } else forget(s, id);
    free(all); free(word); free(field);
}

// The page cannot change what this world says about its field.
static void has_world(Slot *s, void *result, void *json, uint32_t id) {
    Chooser *c = find(s, id);
    const wchar_t *world = SUCCEEDED((HRESULT)(intptr_t)result) && json ? wf_member(json, L"executionContextId") : NULL;
    wchar_t all[100];
    if (!c || !world) { forget(s, id); return; }
    swprintf(all, 100, L"{\"backendNodeId\":%u,\"executionContextId\":%lu}", c->node, wcstoul(world, NULL, 10));
    wf_tool(s, c->session, L"DOM.resolveNode", all, resolved, id);
}

void wf_chooser_opened(Slot *s, const wchar_t *session, const wchar_t *json) {
    const wchar_t *node = wf_member(json, L"backendNodeId");
    wchar_t *frame = wf_string(wf_member(json, L"frameId")), *word = frame ? wf_json(frame) : NULL, *all = word && node ? wf_join(L"{\"worldName\":\"webferatu\",\"frameId\":", word, L"}", NULL) : NULL;
    Chooser *c = all ? calloc(1, sizeof *c) : NULL;
    if (c) {
        *c = (Chooser){ .next = s->panel->choosers, .id = ++choosers, .node = wcstoul(node, NULL, 10), .session = wf_copy(session) };
        s->panel->choosers = c;
        wf_tool(s, session, L"Page.createIsolatedWorld", all, has_world, c->id);
    }
    free(frame); free(word); free(all);
}
