// The tools of the browser for a panel: what its page says in the console, which keys it left, and its fields for files. Also in frames of other sites.
#include "panel.h"
#include <objbase.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

static const IID EVENT_2 = { 0x2dc4959d, 0x1494, 0x4393, { 0x95, 0xba, 0xbe, 0xa4, 0xcb, 0x9e, 0xbd, 0x1b } };

// Both take their function away before the page begins.
static const char CONSOLE[] =
    "(()=>{const tell=self.webferatuSays;if(!tell)return;delete self.webferatuSays;const webkit={messageHandlers:{webferatu:{postMessage:s=>tell(s)}}};" WF_CONSOLE("webferatu") "})()";
// In a world of its own, with a name that no page knows: it can neither fake nor stop it. It hears first, and looks after all others if the page has used the key.
static const char KEYS[] =
    "(()=>{const tell=self.webferatuKeys;if(!tell)return;"
    "addEventListener('keydown',e=>{if(!e.isTrusted)return;tell('down:'+e.keyCode);if(e.isComposing)return;const escape=e.key==='Escape';if(!escape&&(!e.ctrlKey||e.altKey||e.metaKey))return;"
     "const edits=e.composedPath()[0]?.isContentEditable&&[66,73,85].includes(e.keyCode),closes=escape&&(document.fullscreenElement||document.querySelector(':modal,:popover-open')),what=(escape?'escape:':'key:')+e.keyCode+':'+ +e.shiftKey;"
     "setTimeout(()=>{if(!e.defaultPrevented&&!edits&&!closes)tell(what)})},true);"
    "addEventListener('click',e=>{if(e.isTrusted&&e.composedPath().some(n=>n.localName==='a'&&n.href))setTimeout(()=>{if(!e.defaultPrevented)tell('link:')})},true)})()";

wchar_t *wf_copy(const wchar_t *s) { return _wcsdup(s ? s : L""); }

wchar_t *wf_take(void *object, int place) {
    wchar_t *text = NULL;
    if (object) CALL(object, place, (void *, wchar_t **), &text);
    wchar_t *out = wf_copy(text);
    CoTaskMemFree(text);
    return out;
}

wchar_t *wf_join(const wchar_t *first, ...) {
    va_list all, again;
    va_start(all, first);
    va_copy(again, all);
    size_t len = 1;
    for (const wchar_t *s = first; s; s = va_arg(all, const wchar_t *)) len += wcslen(s);
    wchar_t *out = malloc(len * sizeof *out);
    if (out) { *out = 0; for (const wchar_t *s = first; s; s = va_arg(again, const wchar_t *)) wcscat(out, s); }
    va_end(all);
    va_end(again);
    return out;
}

wchar_t *wf_json(const wchar_t *text) {
    char *t = wf_narrow(text);
    wchar_t *out = t ? wf_quoted(L"", (const uint8_t *)t, strlen(t), L"") : NULL;
    free(t);
    return out;
}

void wf_tool(Slot *s, const wchar_t *session, const wchar_t *name, const wchar_t *with, WhenCalled then, uint32_t data) {
    void *w = then ? wf_when(s->life, then, data) : NULL;
    if (s->view && with) CALL(s->view, VIEW_TOOLS_IN, (void *, const wchar_t *, const wchar_t *, const wchar_t *, void *), session, name, with, w);
    RELEASE(w);
}

bool wf_add_script(Slot *s, const char *text) {
    wchar_t *t = wf_wide(text, strlen(text));
    bool good = t && SUCCEEDED(CALL(s->view, VIEW_ADD_SCRIPT, (void *, const wchar_t *, void *), t, NULL));
    free(t);
    return good;
}

static void script_in(Slot *s, const wchar_t *session, const char *text, const wchar_t *world) {
    wchar_t *all = wf_quoted(L"{\"source\":", (const uint8_t *)text, strlen(text), world);
    if (all) wf_tool(s, session, L"Page.addScriptToEvaluateOnNewDocument", all, NULL, 0);
    free(all);
}

// A page can give a name to a worker, and would get what is meant for the world of that name.
const wchar_t *wf_world(void) {
    static wchar_t name[40];
    GUID own;
    if (!*name && SUCCEEDED(CoCreateGuid(&own))) StringFromGUID2(&own, name, 40);
    return name;
}

// Only for the names of errors and for what a page waits for, so it keeps nothing of what it loads.
static const wchar_t SMALL[] = L"{\"maxTotalBufferSize\":0,\"maxResourceBufferSize\":0}";

// A frame of another site is a page of its own for these tools, and so are the frames in it. Each waits until it is set up, so none can open a window for files before.
static void set_up(Slot *s, const wchar_t *session, WhenCalled then) {
    wf_tool(s, session, L"Page.enable", L"{}", NULL, 0);
    wf_tool(s, session, L"Network.enable", SMALL, NULL, 0);
    wf_tool(s, session, L"Page.setInterceptFileChooserDialog", L"{\"enabled\":true}", NULL, 0);
    wf_tool(s, session, L"Runtime.enable", L"{}", NULL, 0);
    wf_tool(s, session, L"Runtime.addBinding", L"{\"name\":\"webferatuSays\"}", NULL, 0);
    wchar_t *keys = *wf_world() ? wf_join(L"{\"name\":\"webferatuKeys\",\"executionContextName\":\"", wf_world(), L"\"}", NULL) : NULL, *in = wf_join(L",\"worldName\":\"", wf_world(), L"\"}", NULL);
    wf_tool(s, session, L"Runtime.addBinding", keys, NULL, 0);
    script_in(s, session, CONSOLE, L"}");
    if (keys && in) script_in(s, session, KEYS, in);
    free(keys); free(in);
    wf_tool(s, session, L"Target.setAutoAttach", L"{\"autoAttach\":true,\"waitForDebuggerOnStart\":true,\"flatten\":true}", then, 0);
    if (*session) wf_tool(s, session, L"Runtime.runIfWaitingForDebugger", L"{}", NULL, 0);
}

static void frame_came(Slot *s, const wchar_t *session, const wchar_t *json) {
    (void)session;
    wchar_t *own = wf_string(wf_member(json, L"sessionId")), *type = wf_string(wf_member(wf_member(json, L"targetInfo"), L"type"));
    // Workers have no keys and no windows, and only go on.
    bool works = type && (wcsstr(type, L"worker") || wcsstr(type, L"worklet"));
    if (own && !works) { wf_session_came(s, own); set_up(s, own, NULL); }
    else if (own) wf_tool(s, own, L"Runtime.runIfWaitingForDebugger", L"{}", NULL, 0);
    free(own); free(type);
}

static void called(Slot *s, const wchar_t *session, const wchar_t *json) {
    (void)session;
    wchar_t *name = wf_string(wf_member(json, L"name")), *text = wf_string(wf_member(json, L"payload"));
    if (name && text && !wcscmp(name, L"webferatuSays")) {
        char *t = wf_narrow(text);
        static const char lost[] = "error:not loaded: ";
        if (t && !strncmp(t, lost, sizeof lost - 1)) wf_missing(s, t + sizeof lost - 1);
        else if (t && strchr(t, ':')) wf_note(s, LINE, 0, 0, 0, 0, t);
        free(t);
    }
    if (name && text && !wcscmp(name, L"webferatuKeys")) {
        unsigned code = 0, shift = 0;
        if (!wcscmp(text, L"link:")) wf_listens_again(s);
        else if (swscanf(text, L"down:%u", &code) == 1) { if (!wf_agent_key(s, code, true)) wf_used_by_person(s); }
        else if (swscanf(text, L"escape:%u", &code) == 1) { if (!wf_agent_key(s, code, false)) wf_let_go(s); }
        else if (swscanf(text, L"key:%u:%u", &code, &shift) == 2 && !wf_agent_key(s, code, false)) wf_shortcut(s, code, MapVirtualKeyW(code, MAPVK_VK_TO_VSC), shift);
    }
    free(name);
    free(text);
}

static void failed(Slot *s, const wchar_t *session, const wchar_t *json) {
    wchar_t *kind = *session ? NULL : wf_string(wf_member(json, L"type"));
    const wchar_t *given = wf_member(json, L"canceled");
    // What has failed can be given up too: the first says why.
    bool known = given && *given == 't' && s->panel->cause;
    if (kind && !wcscmp(kind, L"Document") && !known) { free(s->panel->cause); s->panel->cause = wf_string(wf_member(json, L"errorText")); }
    free(kind);
}

typedef void (*Hears)(Slot *s, const wchar_t *session, const wchar_t *json);
static const struct { const wchar_t *name; Hears f; } EVENTS[] = {
    { L"Target.attachedToTarget", frame_came }, { L"Target.detachedFromTarget", wf_session_gone }, { L"Runtime.bindingCalled", called }, { L"Page.fileChooserOpened", wf_chooser_opened }, { L"Network.loadingFailed", failed }, { L"Input.dragIntercepted", wf_drag_caught },
    { L"Runtime.executionContextCreated", wf_world_came }, { L"Runtime.executionContextDestroyed", wf_world_gone }, { L"Runtime.executionContextsCleared", wf_worlds_gone },
};

static void heard(Slot *s, void *sender, void *args, uint32_t which) {
    enum { SESSION = 4 };
    (void)sender;
    void *wide = NULL;
    wchar_t *json = wf_take(args, TOOLS_JSON);
    QUERY(args, &EVENT_2, &wide);
    wchar_t *session = wf_take(wide, SESSION);
    RELEASE(wide);
    if (json && session) EVENTS[which].f(s, session, json);
    free(json);
    free(session);
}

void wf_set_up_tools(Slot *s, WhenCalled then) {
    for (size_t i = 0; i < sizeof EVENTS / sizeof *EVENTS; i++) wf_hear_tool(s, EVENTS[i].name, heard, (uint32_t)i);
    wf_follow_loads(s);
    // Without a key of ours in it, a page can ask for a passkey and Windows opens nothing.
    wf_tool(s, L"", L"WebAuthn.enable", L"{\"enableUI\":false}", NULL, 0);
    wf_know_page(s);
    set_up(s, L"", then);
}
