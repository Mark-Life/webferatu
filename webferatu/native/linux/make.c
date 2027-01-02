// The view of a panel: its settings, its scripts, and its end.
#define _GNU_SOURCE
#include "panel.h"
#include "../scripts.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// As in view.c, but from each frame. What it says with the secret is no proof: it is a line for the console.
static const char CONSOLE[] = "{const port=window.webkit.messageHandlers.webferatu,raw=port.postMessage.bind(port),now=Date.now,webkit={messageHandlers:{webferatu:{postMessage:s=>raw('%s'+now()+' '+(top===self?location.href:'')+'\\n'+s)}}};(()=>{" WF_CONSOLE("webferatu") "})()}";
static Object *settings_of(const char *browser) {
    Object *s = webkit_settings_new();
    g_object_set(s, "enable-developer-extras", 0, "enable-back-forward-navigation-gestures", 0, "javascript-can-open-windows-automatically", 0, "enable-fullscreen", 0, "enable-smooth-scrolling", 0, "enable-media-stream", 1, "enable-webrtc", 1, NULL);
    // For a check on a computer without a camera.
    if (getenv("WEBFERATU_MOCK_CAMERA")) g_object_set(s, "enable-mock-capture-devices", 1, NULL);
    wf_leave_out(s, true);
    const char *now = webkit_settings_get_user_agent(s), *safari = now ? strstr(now, " Version/") : NULL;
    char *own = NULL;
    if (*browser && safari && asprintf(&own, "%.*s %s", (int)(safari - now), now, browser) > 0) g_object_set(s, "user-agent", own, NULL);
    free(own);
    return s;
}

void wf_build(Page *p, Object *by) {
    Panel *q = p->panel;
    static bool told;
    if (!wf_rooms() && !told) { told = true; wf_line(p, "warn", "webferatu: this system has no bwrap that works, so pages of the web run without the sandbox of WebKit"); }
    p->active = wf_now();
    p->sized = true;
    Page *opener = by ? wf_page_of(by) : NULL;
    p->manager = opener ? g_object_ref(opener->manager) : webkit_user_content_manager_new();
    Object *settings = settings_of(q->browser);
    p->view = by ? g_object_new(webkit_web_view_get_type(), "related-view", by, "user-content-manager", p->manager, "settings", settings, NULL)
                 : g_object_new(webkit_web_view_get_type(), "web-context", q->store->context, "user-content-manager", p->manager, "settings", settings, NULL);
    g_object_unref(settings);
    p->window = wf_new_window();
    wf_hold_view(p);
    ON(p->view, "draw", wf_draws, p);
    ON(p->view, "show-option-menu", wf_lists, p);
    // For WebKit the two have the same scripts, whatever they are given.
    if (opener) memcpy(p->secret, opener->secret, sizeof p->secret);
    else if (wf_hear_scripts(p)) {
        enum { ALL_FRAMES };
        char own[sizeof CONSOLE + 40];
        snprintf(own, sizeof own, CONSOLE, p->secret);
        wf_add_script(p, own, ALL_FRAMES, NULL);
        wf_add_script(p, WF_CURSOR_JS, ALL_FRAMES, WF_WORLD);
    }
    wf_hear_panel(p);
}

Page *wf_speaker(Page *p, const char *address) {
    if (*address) for (Page *o = wf_pages(); o; o = o->next) if (o->panel && o->view && o->manager == p->manager) {
        const char *at = webkit_web_view_get_uri(o->view);
        if (at && !strcmp(at, address)) return o;
    }
    return p;
}

void wf_take_down(Page *p) {
    enum { BY_DATA = 16 };
    wf_no_list(p);
    wf_forget_loads(p);
    g_signal_handlers_disconnect_matched(p->view, BY_DATA, 0, 0, NULL, NULL, p);
    g_signal_handlers_disconnect_matched(p->manager, BY_DATA, 0, 0, NULL, NULL, p);
    g_signal_handlers_disconnect_matched(p->window, BY_DATA, 0, 0, NULL, NULL, p);
    // One that hangs does not end by itself. Else other pages can live in the same process.
    if (p->hung) webkit_web_view_terminate_web_process(p->view); else webkit_web_view_stop_loading(p->view);
    gtk_widget_destroy(p->window);
    g_object_unref(p->manager);
    p->view = p->window = p->manager = NULL;
}
