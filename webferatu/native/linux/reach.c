// Our script in each frame of a panel, and its two doors: one where it asks for something to do, and one where it says what came of it. Both are in our own world, so no page can find them.
#define _GNU_SOURCE
#include "panel.h"
#define WF_SYSTEM "Linux"
#include "../act_js.h"
#include "../eyes_js.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char IN_PAGE[] = {
#embed "agent/in_page.js"
    , 0 };

static const struct { const char *name, *with, *does; } TASKS[] = {
    { "tree", "from,most,look", TREE_JS }, { "at", "x,y,full,top,from", AT_JS }, { "has", "id,from", HAS_JS }, { "holds", "id,other,from,top", HOLDS_JS },
    { "plan", "id,from,kind,fixed,read,look,must,loose,still,seen,top", PLAN_JS }, { "around", "from,k,count,x,y,still,top", AROUND_JS },
    { "type", "id,text,add,from", TYPE_JS }, { "hover", "id,from", HOVER_JS }, { "choose", "id,text,from", CHOOSE_JS }, { "scroll", "id,right,down,from", SCROLL_JS },
    { "there", "from,text", THERE_JS }, { "focus", "from,key,again,strayed,must", FOCUS_JS }, { "guard", "on,drags,id,from,top", GUARD_JS }, { "came", "", CAME_JS },
    { "end", "from,id,to,must,told,look,right,down,top", END_JS }, { "unmark", "", "getSelection().removeAllRanges()" },
};

// `({tree:async({from,most,look})=>{...},...})`, given to what stands in in_page.js.
static char *in_page(void) {
    char *all = NULL; size_t len = 0;
    FILE *f = open_memstream(&all, &len);
    if (!f) return NULL;
    // Without the comments that stand before the function.
    fputs("(()=>{" SECRET_JS "})();", f);
    fprintf(f, "(%s\n)({", strstr(IN_PAGE, "T => {"));
    for (size_t i = 0; i < sizeof TASKS / sizeof *TASKS; i++) fprintf(f, "%s:async({%s})=>{%s},", TASKS[i].name, TASKS[i].with, TASKS[i].does);
    fputs("})", f);
    return fclose(f) ? NULL : all;
}

// From the page itself on, as far as the frames are of its own site.
char *wf_source_script(void) {
    char *all = NULL;
    return asprintf(&all, "let w=window,document=null;try{for(const k of v.way)w=w[k];document=w.document}catch{}if(!document)return null;const path=v.path;%s", SOURCE_JS) < 0 ? NULL : all;
}

static char *text_of(Object *value) { return jsc_value_to_string(value); }

static int asks(Object *manager, Object *value, void *reply, void *data) {
    (void)data;
    char doors[32], door[32], *text = text_of(value);
    snprintf(doors, sizeof doors, "%p", (void *)manager);
    snprintf(door, sizeof door, "%p", webkit_script_message_reply_ref(reply));
    wf_agent_tells("asks", doors, text, door);
    g_free(text);
    return 1;
}
static void says(Object *manager, void *result, void *data) {
    (void)manager; (void)data;
    char *text = text_of(webkit_javascript_result_get_js_value(result));
    wf_agent_tells("says", text, "", "");
    g_free(text);
}

void wf_open_doors(Object *m) {
    enum { ALL_FRAMES = 0, AT_START = 0 };
    static char *script;
    if (!script && !(script = in_page())) return;
    ON(m, "script-message-with-reply-received::webferatuAsks", asks, NULL);
    ON(m, "script-message-received::webferatuSays", says, NULL);
    webkit_user_content_manager_register_script_message_handler_with_reply(m, "webferatuAsks", WF_WORLD);
    webkit_user_content_manager_register_script_message_handler_in_world(m, "webferatuSays", WF_WORLD);
    void *s = webkit_user_script_new_for_world(script, ALL_FRAMES, AT_START, WF_WORLD, NULL, NULL);
    webkit_user_content_manager_add_script(m, s);
    webkit_user_script_unref(s);
}
