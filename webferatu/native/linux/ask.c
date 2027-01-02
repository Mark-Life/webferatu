// What a page asks: dialogs, files, places to save, sign-ins, certificates, camera and place. The app answers. Without an answer it is no, and the system shows nothing.
#define _GNU_SOURCE
#include "panel.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

enum { AT_ONCE = 8, LETTERS = 10000 };
struct Asked { Asked *next; uint32_t n; int kind; Then *then; void *data; unsigned timer; Page *page; };

// The app keeps them apart also when a new process counts from the start.
static uint32_t next_number(void) { static uint32_t n; if (!n) n = (uint32_t)getpid() * 997; return ++n ? n : ++n; }

// Not in the middle of a letter, and none that stands between two words.
static size_t add_word(char *out, const char *word) {
    size_t len = 0, letters = 0;
    for (; word[len] && (letters < LETTERS || (word[len] & 0xc0) == 0x80); len++) letters += (word[len] & 0xc0) != 0x80;
    for (size_t i = 0; i < len; i++) out[i] = word[i] == 0x1f ? ' ' : word[i];
    bool more = word[len];
    strcpy(out + len, more ? "..." : "");
    return len + (more ? 3 : 0);
}

static void take_out(Panel *q, Asked *a) { for (Asked **at = &q->asked; *at; at = &(*at)->next) if (*at == a) { *at = a->next; return; } }

static void answer(Page *p, Asked *a, int how, const char *text, size_t len) {
    Panel *q = p->panel;
    take_out(q, a);
    if (a->timer) g_source_remove(a->timer);
    if (how == SAY_ENOUGH) { q->muted = true; how = SAY_NO; }
    // The page stays, so the load that the app asked for is over.
    if (a->kind == LEAVE_PAGE && how == SAY_NO) { q->quiet = false; q->stays = true; q->begun = q->load; wf_changed(p); }
    Then *then = a->then; void *data = a->data; uint32_t n = a->n;
    free(a);
    p->active = wf_now();
    if (how == SAY_NO) q->refuses = wf_now();
    then(p, how, text ? text : "", len, data, n);
}

static void unask(Page *p, Asked *a) { wf_say(p, UNASKED, a->n, 0, 0, 0, NULL); answer(p, a, SAY_NO, NULL, 0); }

void wf_ask(Page *p, int kind, uint32_t flags, double size, const char *const *words, int count, Then *then, void *data) {
    Panel *q = p->panel;
    bool box = kind <= PROMPT, no = q->gone || p->over || q->muted || (box && (q->quiet || q->trouble || q->ended)) || (kind != LEAVE_PAGE && !*words[0]);
    int open = 0;
    for (Asked *a = q->asked; a; a = a->next) open++;
    if (!no && open >= AT_ONCE) { no = true; wf_line(p, "warn", "webferatu: too many questions at once, so this one got a no"); }
    size_t room = 1;
    for (int i = 0; i < count; i++) room += strlen(words[i]) + 5;
    Asked *a = no ? NULL : calloc(1, sizeof *a), **at = &q->asked;
    char *text = a ? malloc(room) : NULL;
    // Who wants no more questions can still leave.
    if (!text) { free(a); then(p, kind == LEAVE_PAGE ? SAY_YES : SAY_NO, "", 0, data, 0); return; }
    *a = (Asked){ NULL, next_number(), kind, then, data, 0, p };
    while (*at) at = &(*at)->next;
    *at = a;
    size_t len = 0;
    for (int i = 0; i < count; i++) { if (i) text[len++] = 0x1f; len += add_word(text + len, words[i]); }
    text[len] = 0;
    wf_say(p, ASKS, a->n, kind, flags, size, text);
    free(text);
}

static Asked *find(Panel *q, uint32_t n) { Asked *a = q->asked; while (a && a->n != n) a = a->next; return a; }
void wf_reply(Page *p, uint32_t n, int how, const char *text, size_t len) {
    Asked *a = find(p->panel, n);
    if (a) answer(p, a, how, text, len);
}

static int nobody(void *data) { Asked *a = data; a->timer = 0; unask(a->page, a); return 0; }
void wf_waits(Page *p, uint32_t n, double seconds) {
    Asked *a = find(p->panel, n);
    if (a && !a->timer) a->timer = g_timeout_add((unsigned)(seconds * 1000), nobody, a);
}

void wf_unask(Page *p, int first, int last) {
    Panel *q = p->panel;
    // An answer can ask the next question.
    for (int i = 0; i < AT_ONCE; i++) {
        Asked *a = q->asked;
        while (a && (a->kind < first || a->kind > last)) a = a->next;
        if (!a) return;
        unask(p, a);
    }
}
void wf_unask_for(Page *p, void *data) { for (Asked *a = p->panel->asked; a; a = a->next) if (a->data == data) { unask(p, a); return; } }
void wf_ends_asking(Page *p) { while (p->panel->asked) answer(p, p->panel->asked, SAY_NO, NULL, 0); }
bool wf_stands_still(Page *p) { for (Asked *a = p->panel->asked; a; a = a->next) if (a->kind <= LEAVE_PAGE) return true; return false; }

void wf_listens_again(Page *p) {
    Panel *q = p->panel;
    q->muted = false;
    while (q->refused) { Text *t = q->refused; q->refused = t->next; free(t); }
}
void wf_goes_away(Page *p, bool stops) {
    if (wf_stands_still(p) && !stops) p->panel->quiet = true;
    wf_unask(p, ALERT, FILES);
    wf_unask(p, SIGN_IN, WHERE);
    if (!stops) wf_listens_again(p);
}

static char *who(Page *p) { return strdup(p->panel->site ? p->panel->site : ""); }

// Dialogs. The page stands still until they are closed.
static int close_now(void *dialog) { webkit_script_dialog_close(dialog); webkit_script_dialog_unref(dialog); return 0; }
static void closes(Page *p, int how, const char *text, size_t len, void *dialog, uint32_t n) {
    (void)p; (void)len;
    enum { D_ALERT, D_CONFIRM, D_PROMPT };
    int kind = webkit_script_dialog_get_dialog_type(dialog);
    if (kind == D_PROMPT) { if (how == SAY_TEXT || how == SAY_YES) webkit_script_dialog_prompt_set_text(dialog, how == SAY_TEXT ? text : webkit_script_dialog_prompt_get_default_text(dialog)); }
    else if (kind != D_ALERT) webkit_script_dialog_confirm_set_confirmed(dialog, how == SAY_YES);
    // Without a number nobody was asked, and WebKit still looks at it when we come back from `dialog`.
    if (n) close_now(dialog); else g_timeout_add(0, close_now, dialog);
}
static int dialog(Object *view, void *d, Page *p) {
    (void)view;
    static const int KINDS[] = { ALERT, CONFIRM, PROMPT, LEAVE_PAGE };
    int kind = KINDS[webkit_script_dialog_get_dialog_type(d) & 3];
    const char *key = wf_dialog_key();
    if (kind != LEAVE_PAGE && strncmp(webkit_script_dialog_get_message(d) ? webkit_script_dialog_get_message(d) : "", key, WF_KEY)) {
        if (!p->panel->frames) wf_line(p, "warn", "webferatu: no dialog for a frame of another site or in a sandbox");
        p->panel->frames = true;
        closes(p, SAY_NO, "", 0, webkit_script_dialog_ref(d), 0);
        return 1;
    }
    char *by = who(p);
    const char *given = kind == PROMPT ? webkit_script_dialog_prompt_get_default_text(d) : NULL, *said = kind == LEAVE_PAGE ? NULL : webkit_script_dialog_get_message(d) + WF_KEY;
    const char *words[] = { by, said ? said : "", given ? given : "" };
    wf_ask(p, kind, 0, 0, words, kind == LEAVE_PAGE ? 1 : kind == PROMPT ? 3 : 2, closes, webkit_script_dialog_ref(d));
    free(by);
    return 1;
}

// Files for a page: only those that the app named, and that are there.
static void has_files(Page *p, int how, const char *text, size_t len, void *request, uint32_t n) {
    (void)n;
    enum { MOST = 1000 };
    bool many = webkit_file_chooser_request_get_select_multiple(request);
    const char **all = calloc(MOST + 1, sizeof *all);
    int count = 0;
    for (size_t at = 0; all && how == SAY_PATHS && at < len; at += strlen(text + at) + 1) {
        const char *path = text + at;
        struct stat s;
        if (*path == '/' && !stat(path, &s) && !S_ISDIR(s.st_mode)) { if (count < (many ? MOST : 1)) all[count++] = path; continue; }
        char line[4200];
        snprintf(line, sizeof line, "webferatu: no such file for the page: %.4000s", path);
        wf_line(p, "warn", line);
    }
    if (count) webkit_file_chooser_request_select_files(request, all); else webkit_file_chooser_request_cancel(request);
    free(all);
    g_object_unref(request);
}
static int wants_files(Object *view, Object *request, Page *p) {
    (void)view;
    char *by = who(p);
    wf_ask(p, FILES, webkit_file_chooser_request_get_select_multiple(request) ? 1 : 0, 0, (const char *[]){ by }, 1, has_files, g_object_ref(request));
    free(by);
    return 1;
}

// A question that many parts of a page have at the same time is asked once. After a no it is not asked again until somebody goes to a page.
static void signs_in(Page *p, int how, const char *text, size_t len, void *data, uint32_t n) {
    (void)n;
    enum { FOR_SESSION = 1 };
    Panel *q = p->panel; Joined *j = data;
    for (Joined **at = &q->joined; *at; at = &(*at)->next) if (*at == j) { *at = j->next; break; }
    size_t name = strlen(text);
    bool yes = how == SAY_LOGIN && name < len;
    if (how == SAY_NO) {
        size_t size = strlen(j->key) + 1;
        Text *t = malloc(sizeof *t + size);
        if (t) { memcpy(t->text, j->key, size); t->next = q->refused; q->refused = t; }
    }
    for (size_t i = 0; i < j->count; i++) {
        void *c = yes ? webkit_credential_new(text, text + name + 1, FOR_SESSION) : NULL;
        // Without one the page of the server itself comes, which says no.
        webkit_authentication_request_authenticate(j->all[i], c);
        if (c) webkit_credential_free(c);
        g_object_unref(j->all[i]);
    }
    free(j->all); free(j->key); free(j);
}
static int wants_login(Object *view, Object *r, Page *p) {
    (void)view;
    enum { DEFAULT = 1, BASIC, DIGEST, FORM, NTLM };
    Panel *q = p->panel;
    int way = webkit_authentication_request_get_scheme(r);
    const char *host = webkit_authentication_request_get_host(r), *realm = webkit_authentication_request_get_realm(r);
    if ((way != DEFAULT && way != BASIC && way != DIGEST && way != NTLM) || !host) { webkit_authentication_request_authenticate(r, NULL); return 1; }
    void *origin = webkit_authentication_request_get_security_origin(r);
    const char *scheme = origin ? webkit_security_origin_get_protocol(origin) : NULL;
    bool closed = scheme && !strcmp(scheme, "https");
    if (origin) webkit_security_origin_unref(origin);
    char place[600], *key = NULL;
    snprintf(place, sizeof place, "%.500s:%u", host, webkit_authentication_request_get_port(r));
    if (asprintf(&key, "%d %s %s", closed, place, realm ? realm : "") < 0) { webkit_authentication_request_authenticate(r, NULL); return 1; }
    for (Text *t = q->refused; t; t = t->next) if (!strcmp(t->text, key)) { free(key); webkit_authentication_request_authenticate(r, NULL); return 1; }
    Joined *j = q->joined;
    while (j && strcmp(j->key, key)) j = j->next;
    bool first = !j;
    if (first) { j = calloc(1, sizeof *j); *j = (Joined){ q->joined, key, NULL, 0 }; q->joined = j; } else free(key);
    j->all = realloc(j->all, (j->count + 1) * sizeof *j->all);
    j->all[j->count++] = g_object_ref(r);
    if (first) wf_ask(p, SIGN_IN, (webkit_authentication_request_is_retry(r) ? 1 : 0) | (closed ? 2 : 0), 0, (const char *[]){ place, realm ? realm : "" }, 2, signs_in, j);
    return 1;
}

// A yes counts for this certificate of this computer, in this store, until the app ends.
typedef struct { Object *certificate; char *address, *host; uint32_t load; } Doubt;
static void trusts(Page *p, int how, const char *text, size_t len, void *data, uint32_t n) {
    (void)text; (void)len; (void)n;
    Doubt d = *(Doubt *)data;
    free(data);
    Panel *q = p->panel;
    bool still = q->doubted && q->load == d.load && !q->gone;
    if (still) q->doubted = false;
    if (how == SAY_YES && still) {
        webkit_web_context_allow_tls_certificate_for_host(q->store->context, d.certificate, d.host);
        q->coming = q->coming ? q->coming : strdup(d.address);
        webkit_web_view_load_uri(p->view, d.address);
    } else if (still) wf_fails(p, BAD_CERTIFICATE, d.address, NULL);
    g_object_unref(d.certificate);
    free(d.address); free(d.host);
}
static int no_trust(Object *view, const char *address, Object *certificate, unsigned wrong, Page *p) {
    (void)view;
    static const char *const WHY[] = { "nobody that this computer knows has signed the certificate", "the certificate is for another name", "the certificate is not valid yet", "the certificate has expired", "the certificate was called back", "the certificate is signed in a way that is not safe", "the certificate is not good" };
    Panel *q = p->panel;
    char why[700] = "";
    for (int i = 0; i < 7; i++) if (wrong & 1u << i) { size_t at = strlen(why); snprintf(why + at, sizeof why - at, "%s%s", at ? ", " : "", WHY[i]); }
    char *site = wf_site(address), *host = strstr(site, "://");
    host = strdup(host ? host + 3 : site);
    free(site);
    char *name = strdup(host), *port = strrchr(name, ':');
    if (port && !strchr(port, ']')) *port = 0;
    Doubt *d = malloc(sizeof *d);
    *d = (Doubt){ g_object_ref(certificate), strdup(address), name, q->load };
    q->doubted = true;
    if (!strchr(host, ':')) { char *all = NULL; if (asprintf(&all, "%s:443", host) > 0) { free(host); host = all; } }
    wf_ask(p, CERTIFICATE, 0, 0, (const char *[]){ host, why }, 2, trusts, d);
    free(host);
    wf_changed(p);
    return 1;
}

static void may(Page *p, int how, const char *text, size_t len, void *request, uint32_t n) {
    (void)p; (void)text; (void)len; (void)n;
    if (how == SAY_YES) webkit_permission_request_allow(request); else webkit_permission_request_deny(request);
    g_object_unref(request);
}
static int wants_leave(Object *view, Object *r, Page *p) {
    (void)view;
    bool media = g_type_check_instance_is_a(r, webkit_user_media_permission_request_get_type()), place = g_type_check_instance_is_a(r, webkit_geolocation_permission_request_get_type());
    bool sees = media && webkit_user_media_permission_is_for_video_device(r), hears = media && webkit_user_media_permission_is_for_audio_device(r);
    // Cookies of another site in a frame, messages, the screen, the names of the cameras, and what will come: no.
    if ((media && webkit_user_media_permission_is_for_display_device(r)) || !(sees || hears || place)) { webkit_permission_request_deny(r); return 1; }
    char *by = who(p);
    wf_ask(p, place ? WHERE : CAPTURE, (sees ? 1 : 0) | (hears ? 2 : 0), 0, (const char *[]){ by }, 1, may, g_object_ref(r));
    free(by);
    return 1;
}

void wf_hear_questions(Page *p) {
    ON(p->view, "script-dialog", dialog, p);
    ON(p->view, "run-file-chooser", wants_files, p);
    ON(p->view, "authenticate", wants_login, p);
    ON(p->view, "load-failed-with-tls-errors", no_trust, p);
    ON(p->view, "permission-request", wants_leave, p);
}
