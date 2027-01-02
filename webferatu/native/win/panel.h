// A browser page of the app. Nothing that guards a widget holds here.
#pragma once
#include "win.h"

typedef struct Text { struct Text *next; wchar_t text[]; } Text;

// Something that a page waits for. `args`: of the event, `wait`: what holds WebView2 until then.
typedef struct Held { struct Held *next; void *args, *wait; } Held;
typedef struct Question {
    struct Question *next;
    uint32_t n, flags;
    int kind;
    UINT_PTR timer;
    // The same question again waits for the same answer, and after a no it is not asked any more.
    wchar_t *key;
    // Who asks, while it is not asked yet: then `n` is 0.
    wchar_t *who;
    Held *held;
    // Of `then`.
    uint32_t data;
    void (*then)(Slot *s, struct Question *q, int how, wchar_t *const *with, int count);
} Question;

typedef struct File File;
typedef struct Chooser Chooser;

// A frame above the page, in its points at zoom 1, perhaps with an arrow.
enum { ARROW = 5, PARTS_OF_OUTLINE };
typedef struct Outline { void *all, *parts[PARTS_OF_OUTLINE]; Rect4 at; float x, y; bool shown; } Outline;

typedef struct Panel {
    wchar_t profile[72];
    wchar_t *browser;
    // `wanted`: the last address of the app. `coming`: the same, until its page is there. `lost`: one that nothing was loaded from. `at`: of the load that runs. `here`: of the page that is seen.
    wchar_t *wanted, *coming, *lost, *at, *here;
    char *told;
    // Why the network gave no page, as `net::ERR_...`.
    wchar_t *cause;
    int trouble, why;
    // The load that counts.
    uint64_t now;
    // `open`: all is set up. `alive`: a page is there, seen or not. `led`: the app has asked for something since the last trouble.
    bool memory, open, loading, alive, led, failing, halt, file_came, shown;
    // Loads that the app has sent and that have not begun.
    int expects;
    // `leaving`: no page of the load that runs is there yet.
    bool leaving;
    // `distrusted`: the certificate of its server got a no.
    bool distrusted;
    // `child`: a page has opened it. `clears`: it is there to empty a store.
    bool child, clears;
    // `late`: the browser still writes its store, for a panel that has closed.
    bool late;
    // Seconds since the app asked its browser for something and heard nothing. 0: it waits for nothing.
    int waits;
    // `sent_back`: how often its browser did not take it, as that runs with other arguments. `stands`: how often in a row it gave no answer at the end of the wait.
    int sent_back, stands;
    // `muted`: the app wants no more questions of this page. `quiet`: it goes away, so no more dialogs.
    bool muted, quiet;
    // When a click has had its window or its link.
    ULONGLONG spent;
    int dark;
    // What waits until a page that hangs has ended.
    int next_how;
    wchar_t *next_to;
    // Of the page that opens it.
    Held opener;
    Question *questions;
    Text *refused;
    wchar_t *login;
    File *files;
    Chooser *choosers;
    // The sessions of the tools, one for each frame of another site. The worlds of our scripts, and `main_frame` of the page.
    Text *sessions;
    struct World *worlds;
    wchar_t *main_frame;
    // Names that were given to elements, and looks at the page. `first`: the first look that the page of now can have.
    uint32_t names, looks, first;
    struct Pointer *pointer;
    // Above the page: around what the person points at, and the second pointer with what an agent is about to use.
    Outline mark, ghost;
    struct Hands *hands;
    // The person has looked for words. `strayed`: since the last click of the agent, so its keys would go to these.
    bool sought, strayed;
    wchar_t *looked_for, *found_in;
    int searches;
} Panel;

enum { LOAD = 0, BACK, FORWARD, RELOAD, HALT, NOT_NOW };
enum { NO_SERVER = 1, NO_NAME, OFFLINE, TIME_UP, BAD_CERTIFICATE, NOT_SECURE, BAD_ADDRESS, NO_PAGE, HALTED, OTHER };
enum { ALERT = 0, CONFIRM, PROMPT, LEAVE, FILES, SAVE, SIGN_IN, CERTIFICATE, CAPTURE, PLACE };
enum { SAY_NO = 0, SAY_YES, SAY_TEXT, SAY_PATHS, SAY_LOGIN, SAY_ENOUGH };

// panel.c
void wf_changed(Slot *s);
void wf_stays(Slot *s);
bool wf_by_person(Slot *s, BOOL person);
bool wf_for_pages(const wchar_t *address);
void wf_leads_out(Slot *s, const wchar_t *to, BOOL person);

// It is not open yet, and its browser says nothing.
void wf_panel_gives_up(Slot *s);

// silent.c
// There is an end to the waiting for the next sign of its browser.
void wf_waits(Slot *s);

// manners.c
void wf_manners(Slot *s);

// events.c
void wf_listen_asks(Slot *s);

// ask.c
// Takes `q`. Answers it at once if the page may not ask.
void wf_question(Slot *s, Question *q, double size, const wchar_t *const *words, int count);
// The same, but for what many parts of a page ask at the same time.
void wf_question_once(Slot *s, Question *q, const wchar_t *const *words, int count);
// For the camera and the microphone: both come one after the other, and are one question.
void wf_question_soon(Slot *s, Question *q, const wchar_t *who);
Question *wf_new_question(int kind, uint32_t flags, void *args, int place);
void wf_goes_away(Slot *s, bool stops);
void wf_page_began(Slot *s);
void wf_load_failed(Slot *s);
void wf_browser_ended(Slot *s);
void wf_listens_again(Slot *s);
void wf_ends_asking(Slot *s);
void wf_remember(Text **all, const wchar_t *text);
// The site of an address, as `https://a.b:1`. The caller frees it.
wchar_t *wf_site(const wchar_t *address);
wchar_t *wf_host(const wchar_t *address);
// Who asks: a frame in a sandbox has no name of its own, so the page around it stands for it.
wchar_t *wf_who(Slot *s, const wchar_t *site, bool frame);

// files.c
// A path from the disk on.
bool wf_absolute(const wchar_t *path);
void wf_chooser_opened(Slot *s, const wchar_t *session, const wchar_t *json);
void wf_forget_choosers(Slot *s);

// saves.c
void wf_download(Slot *s, void *sender, void *args, uint32_t data);
void wf_stop_files(Slot *s);
void wf_files_break(Slot *s);

// stores.c
void wf_name_profile(Panel *p, const char *store, size_t len);
bool wf_trusts(Slot *s, const wchar_t *what);
void wf_trust(Slot *s, const wchar_t *what);
// Its store is being emptied, so it waits.
bool wf_store_waits(Slot *s);
void wf_empty_store(Slot *s);

// frames.c
void wf_know_page(Slot *s);
void wf_session_came(Slot *s, const wchar_t *session);
void wf_session_gone(Slot *s, const wchar_t *session, const wchar_t *json);
void wf_world_came(Slot *s, const wchar_t *session, const wchar_t *json);
void wf_world_gone(Slot *s, const wchar_t *session, const wchar_t *json);
void wf_worlds_gone(Slot *s, const wchar_t *session, const wchar_t *json);
void wf_forget_frames(Slot *s);

// find.c
void wf_find_words(Slot *s, uint32_t ticket, const char *words, size_t len, bool back);
void wf_forget_search(Slot *s);

// tools.c
// The name of the world of our scripts: no page knows it.
const wchar_t *wf_world(void);
void wf_tool(Slot *s, const wchar_t *session, const wchar_t *name, const wchar_t *with, WhenCalled then, uint32_t data);
void wf_set_up_tools(Slot *s, WhenCalled then);
bool wf_add_script(Slot *s, const char *text);
// A text of an event or of an object of WebView2. The caller frees it, and it is never NULL but without memory.
wchar_t *wf_take(void *object, int place);
wchar_t *wf_copy(const wchar_t *s);
// The pieces one after the other, until NULL.
wchar_t *wf_join(const wchar_t *first, ...);
wchar_t *wf_json(const wchar_t *text);

// hands.c
// A click or a key of the person in the page.
void wf_used_by_person(Slot *s);
// The page goes, or does not answer.
void wf_ends_acting(Slot *s);
void wf_forget_hands(Slot *s);
// Another page is there: what the one before still owed never comes.
void wf_hands_next_page(Slot *s);
// An agent acts, or a page still has an event of it.
bool wf_agent_works(const Slot *s);
// The mouse in the page is that of the agent.
bool wf_agent_acts(const Slot *s);
// Something would open that only a person can answer, and did not.
// A menu now is that of the last right click of the agent, however late it comes.
bool wf_agent_menu(const Slot *s);
void wf_agent_opened(Slot *s);
// press.c
void wf_drag_caught(Slot *s, const wchar_t *session, const wchar_t *json);
// keys.c
// This key was one of the agent. `down`: it begins, else the page left it.
bool wf_agent_key(Slot *s, unsigned code, bool down);
