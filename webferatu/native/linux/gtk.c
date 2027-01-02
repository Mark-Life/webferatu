#define _GNU_SOURCE
#include "gtk.h"
#include <dlfcn.h>
#include <string.h>

#define WF_DEFINE(R, name, args) R (*name) args;
WF_CALLS(WF_DEFINE)

const char *wf_load(void) {
    static const struct { const char *name; void **at; } all[] = {
#define WF_NAME(R, name, args) { #name, (void **)&name },
        WF_CALLS(WF_NAME)
    };
    // All others come with it.
    void *lib = dlopen("libwebkit2gtk-4.1.so.0", RTLD_NOW | RTLD_GLOBAL);
    if (!lib) return "libwebkit2gtk-4.1.so.0";
    for (size_t i = 0; i < sizeof all / sizeof *all; i++) {
        void *f = dlsym(lib, all[i].name);
        if (!f) return all[i].name;
        memcpy(all[i].at, &f, sizeof f);
    }
    return NULL;
}
