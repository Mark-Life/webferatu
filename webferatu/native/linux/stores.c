// What sites keep in panels: a folder for each store, only for this person, in the folder of this app.
#define _GNU_SOURCE
#include "panel.h"
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <ftw.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>

enum { LONGEST_NAME = 100, WRITES = 3000 };
static Store *stores;
static bool kept;

bool wf_keeps_signs(void) { return kept; }

// A folder of ours, that nobody else can read or has put there.
static bool own_folder(const char *path) {
    struct stat s;
    if (mkdir(path, 0700) && errno != EEXIST) return false;
    return !lstat(path, &s) && S_ISDIR(s.st_mode) && s.st_uid == geteuid() && (!(s.st_mode & 077) || !chmod(path, 0700));
}

static bool all_panels(char *out, size_t room) {
    char exe[4096];
    ssize_t n = readlink("/proc/self/exe", exe, sizeof exe - 1);
    if (n <= 0) return false;
    exe[n] = 0;
    const char *name = strrchr(exe, '/'), *data = g_get_user_data_dir();
    // The first two can be there for others too.
    if (snprintf(out, room, "%s/webferatu", data) >= (int)room - 300) return false;
    for (char *c = out + 1; *c; c++) if (*c == '/') { *c = 0; mkdir(out, 0700); *c = '/'; }
    mkdir(out, 0700);
    size_t at = strlen(out);
    snprintf(out + at, room - at, "/%s", name ? name + 1 : exe);
    mkdir(out, 0700);
    strcat(out, "/panels");
    return own_folder(out);
}

// A name as it is, when each sign in it is good for a folder. Else its hash: two names never have the same one.
static bool folder_of(const char *store, char *out, size_t room) {
    if (!all_panels(out, room)) return false;
    bool plain = strlen(store) <= LONGEST_NAME && *store != '.' && *store != '~';
    for (const char *c = store; *c; c++) plain = plain && (isalnum((unsigned char)*c) || strchr("-_. ", *c));
    enum { SHA256 = 2 };
    char *hash = plain ? NULL : g_compute_checksum_for_string(SHA256, store, -1);
    size_t at = strlen(out);
    bool fits = snprintf(out + at, room - at, hash ? "/~%s" : "/%s", hash ? hash : store) < (int)(room - at) - 20;
    g_free(hash);
    return fits;
}

static int drop_one(const char *path, const struct stat *s, int kind, struct FTW *at) { (void)s; (void)kind; (void)at; remove(path); return 0; }
// Never through a link.
static void drop_all(const char *folder) { enum { FILES = 16 }; nftw(folder, drop_one, FILES, FTW_DEPTH | FTW_PHYS); }

// In it each `forget` starts a folder with the next number. What is left of those before is dropped.
static unsigned newest(const char *folder, bool drop) {
    unsigned most = 0;
    for (int pass = 0; pass < 2; pass++) {
        DIR *all = opendir(folder);
        for (struct dirent *e; all && (e = readdir(all));) {
            unsigned n = (unsigned)strtoul(e->d_name, NULL, 10);
            char path[4400];
            if (!n) continue;
            if (!pass && n > most) most = n;
            if (pass && drop && n < most && snprintf(path, sizeof path, "%s/%u", folder, n) < (int)sizeof path) drop_all(path);
        }
        if (all) closedir(all);
    }
    return most;
}

// A process that ends holds its stores until WebKit has written what came last. So a program that starts again at once waits for that.
static int lock_of(const char *folder, int how) {
    enum { TRIES = 30, EACH = 100000 };
    char path[4200];
    snprintf(path, sizeof path, "%s/lock", folder);
    int fd = open(path, O_RDWR | O_CREAT | O_CLOEXEC | O_NOFOLLOW, 0600);
    for (int i = 0; i < TRIES && fd >= 0 && flock(fd, how | LOCK_NB); i++) usleep(EACH);
    return fd;
}
void wf_hold_stores(void) { for (Store *s = stores; s; s = s->next) if (s->name && !s->old) lock_of(s->folder, LOCK_EX); }

static Object *context_of(Store *s) {
    enum { BROWSER = 2, SQLITE = 1 };
    Object *data = NULL;
    if (s->name) {
        char path[4200];
        snprintf(path, sizeof path, "%s/%u", s->folder, s->turn);
        if (!own_folder(path)) return NULL;
        data = g_object_new(webkit_website_data_manager_get_type(), "base-data-directory", path, "base-cache-directory", path, NULL);
    }
    // A page of another site gets another process.
    Object *c = data ? g_object_new(webkit_web_context_get_type(), "website-data-manager", data, "process-swap-on-cross-site-navigation-enabled", 1, NULL) : webkit_web_context_new_ephemeral();
    if (data) g_object_unref(data);
    data = webkit_web_context_get_website_data_manager(c);
    webkit_website_data_manager_set_itp_enabled(data, 1);
    // Else it asks the keyring of the session, with a window.
    webkit_website_data_manager_set_persistent_credential_storage_enabled(data, 0);
    if (s->name) {
        char path[4300];
        snprintf(path, sizeof path, "%s/%u/cookies.sqlite", s->folder, s->turn);
        webkit_cookie_manager_set_persistent_storage(webkit_web_context_get_cookie_manager(c), path, SQLITE);
    }
    webkit_web_context_set_sandbox_enabled(c, wf_rooms());
    webkit_web_context_set_cache_model(c, BROWSER);
    wf_hear_files(c);
    return c;
}

Store *wf_same_store(Store *s) { s->pages++; return s; }

Store *wf_store(const char *name, char *why, size_t room) {
    for (Store *s = stores; s; s = s->next) if (*name && s->name && !s->old && !strcmp(s->name, name)) {
        if (!s->context && !(s->context = context_of(s))) { snprintf(why, room, "the folder %.3000s is not only for this person", s->folder); return NULL; }
        return wf_same_store(s);
    }
    Store *s = calloc(1, sizeof *s);
    if (!s) return NULL;
    if (*name) {
        if (!folder_of(name, s->folder, sizeof s->folder) || !own_folder(s->folder)) {
            snprintf(why, room, "there is no folder that is only for this person: %.3000s", *s->folder ? s->folder : g_get_user_data_dir());
            free(s);
            return NULL;
        }
        close(lock_of(s->folder, LOCK_SH));
        s->name = strdup(name);
        s->turn = newest(s->folder, true);
        if (!s->turn) s->turn = 1;
        kept = true;
    }
    s->context = context_of(s);
    s->next = stores; stores = s;
    if (!s->context) { snprintf(why, room, "the folder %.3000s is not only for this person", s->folder); return NULL; }
    return wf_same_store(s);
}

static int drop_late(void *path) { drop_all(path); free(path); return 0; }

// The store stays open until the program ends: its session has sign-ins that are on no disk.
static void ends(Store *s) {
    if (s->pages || (s->name && !s->old)) return;
    for (Store **at = &stores; *at; at = &(*at)->next) if (*at == s) { *at = s->next; break; }
    if (s->context) g_object_unref(s->context);
    char *path = NULL;
    // WebKit still writes into it for a moment.
    if (s->name && asprintf(&path, "%s/%u", s->folder, s->turn) > 0) g_timeout_add(WRITES, drop_late, path);
    free(s->name);
    free(s);
}
void wf_leave_store(Store *s) { if (!s) return; s->pages--; ends(s); }

Store *wf_newer(Store *s) {
    for (Store *o = stores; s->old && o; o = o->next) if (!o->old && o->name && !strcmp(o->name, s->name)) {
        if (!o->context) o->context = context_of(o);
        return o->context ? o : s;
    }
    return s;
}

// Forgotten, and nobody has used it since: then nothing of it stays.
static int rests(void *data) {
    char *name = data;
    Store *last = NULL;
    for (Store *s = stores; s; s = s->next) if (s->name && !strcmp(s->name, name)) { if (s->old || s->pages || s->context) { free(name); return 0; } last = s; }
    free(name);
    for (Store **at = &stores; last && *at; at = &(*at)->next) if (*at == last) {
        *at = last->next;
        drop_all(last->folder);
        free(last->name); free(last);
        break;
    }
    return 0;
}

void wf_forget_store(const char *name) {
    enum { ALL = (1 << 14) - 1 };
    Store *s = stores;
    while (s && (!s->name || s->old || strcmp(s->name, name))) s = s->next;
    if (!s) {
        char folder[4096];
        struct stat there;
        if (!folder_of(name, folder, sizeof folder) || lstat(folder, &there)) return;
        close(lock_of(folder, LOCK_SH));
        drop_all(folder);
        return;
    }
    Store *next = calloc(1, sizeof *next);
    if (!next) return;
    *next = (Store){ .next = stores, .name = strdup(name), .turn = s->turn + 1 };
    memcpy(next->folder, s->folder, sizeof next->folder);
    stores = next;
    char path[4200];
    snprintf(path, sizeof path, "%s/%u", next->folder, next->turn);
    own_folder(path);
    s->old = true;
    // Pages that are open have nothing of it any more, and the next that they load has the new one.
    if (s->context) webkit_website_data_manager_clear(webkit_web_context_get_website_data_manager(s->context), ALL, 0, NULL, NULL, NULL);
    ends(s);
    g_timeout_add(WRITES + 500, rests, strdup(name));
}
