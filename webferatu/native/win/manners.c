// What a panel does not have, its menu, and its dark look. Whatever would open a window of Windows or of Edge ends here.
#include "panel.h"
#include <dwmapi.h>
#include <stdlib.h>

static const IID SETTINGS = { 0x488dc902, 0x35ef, 0x42d2, { 0xbc, 0x7d, 0x94, 0xb6, 0x5c, 0x4b, 0xc4, 0x9c } };
static const IID VIEW_25 = { 0xb5a86092, 0xdf50, 0x5b4f, { 0xa1, 0x7b, 0x6c, 0x8f, 0x8b, 0x40, 0xb7, 0x71 } };
static const IID VIEW_27 = { 0x00fbe33b, 0x8c07, 0x517c, { 0xaa, 0x23, 0x0d, 0xdd, 0x4b, 0x5f, 0x6f, 0xa0 } };

// There is no print, as its panel would lie over the page. No passkeys: without this name a site offers another way.
static const char QUIET[] =
    "(()=>{const put=(o,k,value)=>{try{Object.defineProperty(o,k,{value,writable:false,configurable:false})}catch{}};put(self,'print',()=>{});delete self.PublicKeyCredential;"
    "if(self.CredentialsContainer)for(const k of ['get','create']){const own=CredentialsContainer.prototype[k],{apply}=Reflect;put(CredentialsContainer.prototype,k,function(o){return o&&(o.publicKey||o.identity||o.otp||o.digital)?Promise.reject(new DOMException('This app has no passkeys','NotAllowedError')):apply(own,this,arguments)})}"
    WF_NO_PRINT_JS
    // Chromium would wait for an answer that nobody can give.
    "if(self.Document)put(Document.prototype,'requestStorageAccess',function(){return this.hasStorageAccess().then(yes=>{if(!yes)throw new DOMException('This app keeps the cookies of a frame apart','NotAllowedError')})});"
    "for(const k of ['SpeechRecognition','webkitSpeechRecognition','documentPictureInPicture'])delete self[k];"
    "if(self.MediaDevices)put(MediaDevices.prototype,'getDisplayMedia',()=>Promise.reject(new DOMException('This app does not show the screen','NotAllowedError')))})()";

// What opens a window of the system, or one that nothing of ours could follow, is not in the menu.
static void menu(Slot *s, void *sender, void *args, uint32_t data) {
    static const wchar_t *const KEPT[] = { L"back", L"forward", L"reload", L"undo", L"redo", L"cut", L"copy", L"paste", L"pasteAndMatchStyle", L"selectAll", L"copyLinkLocation", L"copyImage", L"copyImageLocation", L"openLinkInNewWindow" };
    enum { ITEMS = 3, COUNT = 3, GET, REMOVE, NAME = 3 };
    enum { NO_MENU = 8 };
    (void)sender; (void)data;
    if (wf_agent_works(s) || wf_agent_menu(s)) { CALL(args, NO_MENU, (void *, BOOL), TRUE); wf_agent_opened(s); return; }
    void *all = NULL;
    UINT32 count = 0;
    CALL(args, ITEMS, (void *, void **), &all);
    if (all) CALL(all, COUNT, (void *, UINT32 *), &count);
    while (count--) {
        void *item = NULL;
        CALL(all, GET, (void *, UINT32, void **), count, &item);
        wchar_t *name = wf_take(item, NAME);
        bool kept = false;
        for (size_t i = 0; name && i < sizeof KEPT / sizeof *KEPT; i++) kept = kept || !wcscmp(name, KEPT[i]);
        free(name);
        RELEASE(item);
        if (!kept) CALL(all, REMOVE, (void *, UINT32), count);
    }
    RELEASE(all);
}

static void cancels(Slot *s, void *sender, void *args, uint32_t data) { (void)s; (void)sender; (void)data; CALL(args, 4, (void *, BOOL), TRUE); }

static void set_up(Slot *s) {
    enum { GET_NAME = 21, PUT_NAME, PDF = 34, NO_FILES_OF_PDF = 1 | 2 | 4 | 0x1000 };
    void *plain = NULL, *settings = NULL;
    CALL(s->view, VIEW_SETTINGS, (void *, void **), &plain);
    if (plain) QUERY(plain, &SETTINGS, &settings);
    RELEASE(plain);
    if (!settings) return;
    const int off[] = { SETTINGS_DIALOGS, SETTINGS_STATUS, SETTINGS_TOOLS, SETTINGS_HOST_OBJECTS, SETTINGS_ZOOM, SETTINGS_BROWSER_KEYS, SETTINGS_PASSWORDS, SETTINGS_FILL_IN };
    for (size_t i = 0; i < sizeof off / sizeof *off; i++) CALL(settings, off[i], (void *, BOOL), FALSE);
    CALL(settings, PDF, (void *, int), NO_FILES_OF_PDF);
    wchar_t *name = s->panel->browser ? wf_take(settings, GET_NAME) : NULL, *edge = name ? wcsstr(name, L" Edg/") : NULL;
    if (edge) *edge = 0;
    wchar_t *all = name ? wf_join(name, L" ", s->panel->browser, NULL) : NULL;
    if (all) CALL(settings, PUT_NAME, (void *, const wchar_t *), all);
    free(all); free(name);
    RELEASE(settings);
}

// A page is told when the window of the app gets dark. Without this it would follow Windows.
void wf_panel_look(Slot *s) {
    BOOL dark = FALSE;
    if (!s->view || FAILED(DwmGetWindowAttribute(s->in->hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof dark)) || s->panel->dark == (dark != 0)) return;
    s->panel->dark = dark != 0;
    wf_tool(s, L"", L"Emulation.setEmulatedMedia", dark ? L"{\"features\":[{\"name\":\"prefers-color-scheme\",\"value\":\"dark\"}]}" : L"{\"features\":[{\"name\":\"prefers-color-scheme\",\"value\":\"light\"}]}", NULL, 0);
}

void wf_manners(Slot *s) {
    void *wide = NULL;
    set_up(s);
    wf_listen(s->view, VIEW_ON_MENU, s->life, menu);
    QUERY(s->view, &VIEW_25, &wide);
    if (wide) wf_listen(wide, VIEW_ON_SAVE_AS, s->life, cancels);
    RELEASE(wide);
    QUERY(s->view, &VIEW_27, &wide);
    if (wide) wf_listen(wide, VIEW_ON_SCREEN, s->life, cancels);
    RELEASE(wide);
    s->panel->dark = -1;
    wf_panel_look(s);
    wf_add_script(s, QUIET);
}
