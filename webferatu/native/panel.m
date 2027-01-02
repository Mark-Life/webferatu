// One panel: a browser page that goes where the person leads it. Nothing of page.m or of `wf_guard` holds here.
#include "panel.h"
#import <CommonCrypto/CommonDigest.h>
#import <QuartzCore/QuartzCore.h>

extern void *blood_mac_nswindow(uint64_t host);

enum { LOAD = 0, BACK, FORWARD, RELOAD, STOP };
enum { NO_SERVER = 1, NO_NAME, OFFLINE, TIME_UP, BAD_CERTIFICATE, NOT_SECURE, BAD_ADDRESS, NO_PAGE, HALTED, OTHER };
// As long as WebKit itself takes what follows for the work of a click. After a close a page has `LEAVES` to answer, or its process is ended.
static const double CLICK = 5, LEAVES = 2, SOON = 3;
// Blood counts its pages from 1 on. Those that a page opens are counted from here.
static uint32_t opened = 0x40000000;

static NSData *digest(NSString *s) {
    NSData *d = [s dataUsingEncoding:NSUTF8StringEncoding]; NSMutableData *out = [NSMutableData dataWithLength:CC_SHA256_DIGEST_LENGTH];
    CC_SHA256(d.bytes, (CC_LONG)d.length, out.mutableBytes);
    return out;
}
NSUUID *wf_store_id(NSString *name) { return [[NSUUID alloc] initWithUUIDBytes:digest([@"webferatu store " stringByAppendingString:name]).bytes]; }

static NSData *key_of(NSString *store) { return [digest([@"webferatu key " stringByAppendingString:store]) subdataWithRange:NSMakeRange(0, 16)]; }

// An empty name: only in memory. nil: this macOS has no stores with a name.
static WKWebsiteDataStore *store_of(NSString *name) {
    if (!name.length) return WKWebsiteDataStore.nonPersistentDataStore;
    if (@available(macOS 14, *)) return [WKWebsiteDataStore dataStoreForIdentifier:wf_store_id(name)];
    return nil;
}

// A program that ends at once would lose the newest cookies.
static void flush(WKWebsiteDataStore *s) {
    SEL now = NSSelectorFromString(@"_flushCookiesToDiskWithCompletionHandler:");
    if (s.persistent && [s.httpCookieStore respondsToSelector:now]) ((void (*)(id, SEL, void (^)(void)))[s.httpCookieStore methodForSelector:now])(s.httpCookieStore, now, ^{});
}

// Safari has the number of macOS in its name, but for the old ones.
static NSString *safari(void) {
    NSInteger v = NSProcessInfo.processInfo.operatingSystemVersion.majorVersion;
    return [NSString stringWithFormat:@"Version/%ld.0 Safari/605.1.15", (long)(v < 26 ? v + 3 : v)];
}

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
static WKProcessPool *pool(void) { static WKProcessPool *all; if (!all) all = [WKProcessPool new]; return all; }
#pragma clang diagnostic pop

static int trouble_of(NSError *e) {
    if (![e.domain isEqual:NSURLErrorDomain]) return e.code == 101 ? BAD_ADDRESS : e.code == 102 ? NO_PAGE : OTHER;
    switch (e.code) {
        case NSURLErrorCannotConnectToHost: case NSURLErrorNetworkConnectionLost: return NO_SERVER;
        case NSURLErrorCannotFindHost: case NSURLErrorDNSLookupFailed: return NO_NAME;
        case NSURLErrorNotConnectedToInternet: return OFFLINE;
        case NSURLErrorTimedOut: return TIME_UP;
        case NSURLErrorAppTransportSecurityRequiresSecureConnection: return NOT_SECURE;
        case NSURLErrorBadURL: case NSURLErrorUnsupportedURL: return BAD_ADDRESS;
        case NSURLErrorCancelled: return HALTED;
    }
    return e.code <= NSURLErrorSecureConnectionFailed && e.code >= NSURLErrorClientCertificateRequired ? BAD_CERTIFICATE : OTHER;
}

// To another place in the same page: nothing loads.
static bool jumps(NSURL *from, NSURL *to) {
    NSString *(^bare)(NSURL *) = ^(NSURL *u) { return [u.absoluteString componentsSeparatedByString:@"#"][0]; };
    return to.fragment && from && [bare(from) isEqual:bare(to)];
}
static bool for_pages(NSURL *u) { return [@[@"http", @"https", @"about", @"data", @"blob"] containsObject:u.scheme.lowercaseString ?: @""]; }

@implementation WFPanel
- (void)begin:(WKWebViewConfiguration *)c above:(NSView *)blood {
    WFBrowser *p = [[WFBrowser alloc] initWithFrame:NSMakeRect(0, 0, 800, 600) configuration:c];
    p.panel = self; p.navigationDelegate = self; p.UIDelegate = self;
    p.allowsBackForwardNavigationGestures = YES; p.allowsMagnification = YES; p.allowsLinkPreview = NO;
    for (NSString *k in self.watched_names) [p addObserver:self forKeyPath:k options:0 context:NULL];
    [self hold_page:p];
    wf_keeps_keys(p, YES);
    wf_follow_requests(self);
    self.started = true;
    [blood.superview addSubview:self positioned:NSWindowAbove relativeTo:blood];
    wf_add(self);
}
- (NSArray *)watched_names { return @[@"URL", @"title", @"loading", @"canGoBack", @"canGoForward"]; }
- (void)observeValueForKeyPath:(NSString *)k ofObject:(id)o change:(NSDictionary *)c context:(void *)x { [self changed]; }
- (void)stand:(NSRect)all shown:(NSRect)show {
    [super stand:all shown:show];
    if (!NSEqualRects(self.page.frame, self.box.bounds)) { self.page.frame = self.box.bounds; wf_moved(self.window_id); }
    if (NSIsEmptyRect(show)) { [self hide]; return; }
    if (self.hidden) { self.hidden = NO; wf_moved(self.window_id); [self watch]; }
}

- (bool)loads_now { return self.page.loading && !self.stays; }
- (bool)goes_soon { return self.allowed && CACurrentMediaTime() - self.allowed < SOON; }
// WebKit names the address that is coming before its page is there. Only one that the app asked for may stand over the page of another.
- (NSString *)address {
    WKWebView *p = self.page; WKBackForwardListItem *here = p.backForwardList.currentItem;
    if (self.lost) return self.lost;
    if (self.loads_now && self.coming && self.own == self.now) return self.coming;
    return (p.loading ? here.URL : here ? p.URL : nil).absoluteString ?: self.child ? @"about:blank" : @"";
}
// A jump inside a page is no load: only the end of `loading` tells of it.
- (void)show_after_jump {
    if (!self.jump || self.jump != self.now || self.jump == self.begun || self.page.loading || self.ended) return;
    [self clear];
    self.jump = nil; self.page.hidden = NO; self.quiet = false;
}
// Several of these come in one turn.
- (void)changed {
    if (self.soon) return;
    self.soon = true;
    __weak WFPanel *me = self;
    dispatch_async(dispatch_get_main_queue(), ^{ me.soon = false; [me tell]; });
}
- (void)tell {
    WKWebView *p = self.page;
    if (!p || self.dead) return;
    if (!self.loads_now) self.coming = nil;
    [self show_after_jump];
    bool back = p.canGoBack || (self.trouble && p.backForwardList.currentItem);
    uint32_t can = (self.loads_now ? 1 : 0) | (back ? 2 : 0) | (p.canGoForward ? 4 : 0);
    NSString *title = self.trouble ? @"" : [p.title ?: @"" stringByReplacingOccurrencesOfString:@"\n" withString:@" "];
    NSString *text = [NSString stringWithFormat:@"%@\n%@\n%@", self.address, title, self.why ?: @""];
    NSString *all = [NSString stringWithFormat:@"%u %d %@", can, self.trouble, text];
    if ([all isEqual:self.told]) return;
    self.told = all;
    wf_note(self, PAGE, can, self.trouble, 0, 0, text);
}
- (void)hide { [self.pointer stop]; [super hide]; }
// The page before would stand under an address that is not its own.
- (void)fails:(int)trouble at:(NSString *)address why:(NSString *)why {
    [self.pointer stop];
    self.trouble = trouble; self.lost = address; self.why = why;
    self.led = false; self.jump = nil;
    [self page_began];
    [self unfocus];
    self.page.hidden = YES;
    [self run_later];
    [self changed];
}
- (void)clear { self.trouble = 0; self.lost = nil; self.why = nil; [self changed]; }

- (void)load:(NSString *)address {
    NSURL *u = [NSURL URLWithString:address];
    if (!u || !for_pages(u)) { [self.page stopLoading]; [self fails:BAD_ADDRESS at:address why:nil]; return; }
    [self clear];
    self.wanted = self.coming = address;
    self.own = self.now = [self.page loadRequest:[NSURLRequest requestWithURL:u]];
}
- (void)go:(uint32_t)how to:(NSString *)address {
    WKWebView *p = self.page; __weak WFPanel *me = self;
    self.spent = true; self.halt = false; self.asked_web = CACurrentMediaTime();
    [self goes_away:how == STOP];
    if (how != STOP) self.stays = false;
    if (self.hung && how != STOP && wf_kill(p)) { self.then = ^{ [me go:how to:address]; }; return; }
    WKNavigation *before = self.now, *next = nil;
    if (how != STOP) { self.led = true; self.coming = nil; }
    if (how == LOAD) [self load:address];
    // Stopped before it has begun, a load would count as loading for ever. So that waits for its begin.
    else if (how == STOP) { self.halt = self.loads_now && self.now != self.begun; if (!self.halt) [p stopLoading]; }
    else if (how == RELOAD && self.lost) [self load:self.lost];
    else if (how == RELOAD) next = [p reload];
    else if (how == FORWARD) next = [p goForward];
    // The page that failed is not in the list of WebKit: the one before it is still there.
    else if (self.trouble && p.backForwardList.currentItem) {
        [self clear];
        if (self.ended) next = [p goToBackForwardListItem:p.backForwardList.currentItem]; else p.hidden = NO;
    }
    else next = [p goBack];
    if (next) self.own = self.now = next;
    if (how == STOP || self.now == before) { self.led = false; return; }
    self.jump = p.hidden || self.quiet ? self.now : nil;
    if (self.jump) wf_js(p, @"", nil, nil, wf_world(), ^(id r, NSError *e) { [me changed]; });
}
// What runs in a page waits for the first one.
- (void)when_ready:(void (^)(void))f {
    if (self.page.backForwardList.currentItem || !self.page.loading || self.child) { [super when_ready:f]; return; }
    if (!self.later) self.later = [NSMutableArray new];
    [self.later addObject:f];
}
- (void)run_later {
    NSArray<void (^)(void)> *all = self.later; self.later = nil;
    if (!all) return;
    wf_js(self.page, @"if(document.readyState==='loading')await new Promise(r=>addEventListener('DOMContentLoaded',r,{once:true}))", nil, nil, wf_world(), ^(id r, NSError *e) { for (void (^f)(void) in all) [self when_ready:f]; });
}
- (bool)by_person { return !self.spent && CACurrentMediaTime() - self.touched < CLICK; }

- (void)webView:(WKWebView *)w decidePolicyForNavigationAction:(WKNavigationAction *)a decisionHandler:(void (^)(WKNavigationActionPolicy))answer {
    NSURL *u = a.request.URL;
    // The page that is hidden behind a trouble may not come back by itself.
    bool alone = self.trouble && !self.led && a.targetFrame.mainFrame;
    bool page = for_pages(u) && !self.gone && !alone;
    if (a.targetFrame.mainFrame && a.navigationType == WKNavigationTypeLinkActivated && CACurrentMediaTime() - self.touched < CLICK) [self listens_again];
    if (page && a.shouldPerformDownload) { answer([self takes_file:u] ? 2 : WKNavigationActionPolicyCancel); return; }
    if (page && a.targetFrame.mainFrame && !jumps(w.URL, u)) self.allowed = CACurrentMediaTime();
    answer(page ? WKNavigationActionPolicyAllow : WKNavigationActionPolicyCancel);
    if (alone) return;
    else if (!page && self.by_person) { self.spent = true; wf_note(self, LINK, 0, 0, 0, 0, u.absoluteString); }
    else if (!page) wf_line(self, @"warn", [NSString stringWithFormat:@"webferatu: not opened: %@", u.absoluteString]);
}
- (void)webView:(WKWebView *)w decidePolicyForNavigationResponse:(WKNavigationResponse *)r decisionHandler:(void (^)(WKNavigationResponsePolicy))answer {
    NSHTTPURLResponse *h = [r.response isKindOfClass:NSHTTPURLResponse.class] ? (NSHTTPURLResponse *)r.response : nil;
    bool file = !r.canShowMIMEType || [[h valueForHTTPHeaderField:@"Content-Disposition"].lowercaseString hasPrefix:@"attachment"];
    answer(!file ? WKNavigationResponsePolicyAllow : [self takes_file:r.response.URL] ? 2 : WKNavigationResponsePolicyCancel);
}
// The policy "download" is 2 in both lists.
- (bool)takes_file:(NSURL *)u {
    if (self.muted || self.gone) return false;
    if (@available(macOS 11.3, *)) return true;
    wf_line(self, @"warn", [NSString stringWithFormat:@"webferatu: downloads need macOS 11.3: %@", u.absoluteString]);
    return false;
}
- (void)webView:(WKWebView *)w didStartProvisionalNavigation:(WKNavigation *)n {
    self.now = self.begun = n; self.stays = false; self.allowed = 0;
    [self changed];
    if (self.halt) { self.halt = false; [w stopLoading]; }
}
- (void)webView:(WKWebView *)w didCommitNavigation:(WKNavigation *)n {
    self.ended = false; self.jump = nil; self.coming = nil; self.allowed = 0;
    self.sought = self.strayed = false;
    self.missing = nil; self.first = self.looks + 1;
    wf_note(self, BEGAN, 0, 0, 0, 0, nil);
    [self page_began];
    [self clear];
    w.hidden = NO;
    [self run_later];
    [self watch];
}
- (void)webView:(WKWebView *)w didFinishNavigation:(WKNavigation *)n { [self run_later]; flush(w.configuration.websiteDataStore); [self watch]; }
- (void)webView:(WKWebView *)w didFailProvisionalNavigation:(WKNavigation *)n withError:(NSError *)e {
    int trouble = trouble_of(e);
    self.allowed = 0;
    if (n == self.now) { self.quiet = false; [self load_failed]; }
    // Where a page is, a load that was stopped or became a download changes nothing.
    bool stays = w.backForwardList.currentItem && !w.hidden;
    if (n != self.now || ((trouble == HALTED || trouble == NO_PAGE) && stays)) return;
    [self fails:trouble at:[e.userInfo[NSURLErrorFailingURLErrorKey] absoluteString] ?: self.wanted why:trouble == OTHER ? e.localizedDescription : nil];
}
- (void)webViewWebContentProcessDidTerminate:(WKWebView *)w {
    self.asking = self.hung = false; self.ended = true;
    ((WFBrowser *)w).owed = 0;
    w.hidden = YES;
    if (self.then) { void (^then)(void) = self.then; self.then = nil; then(); return; }
    [self unfocus];
    [self.pointer stop];
    [self ends_acting];
    [self page_began];
    wf_note(self, STOPPED, CRASHED, 0, 0, 0, nil);
    [self run_later];
}

// A page gets one new window for a click, as a blocker of popups allows. It must be of this configuration, or the two could not talk.
- (WKWebView *)webView:(WKWebView *)w createWebViewWithConfiguration:(WKWebViewConfiguration *)c forNavigationAction:(WKNavigationAction *)a windowFeatures:(WKWindowFeatures *)f {
    if (!self.by_person) { wf_line(self, @"warn", [NSString stringWithFormat:@"webferatu: no new window without a click: %@", a.request.URL.absoluteString]); return nil; }
    NSURL *to = a.request.URL;
    self.spent = true;
    if (to.absoluteString.length && !for_pages(to)) { wf_note(self, LINK, 0, 0, 0, 0, to.absoluteString); return nil; }
    WFPanel *s = [[WFPanel alloc] initAt:self.window_id n:opened++ blood:self.blood];
    s.store = self.store; s.child = true;
    [s begin:c above:self.blood];
    wf_note(s, OPENED, self.n, 0, 0, 0, nil);
    return s.page;
}
// An empty menu does not open. Later is too late: an open one stops the app.
- (void)_webView:(WKWebView *)w getContextMenuFromProposedMenu:(NSMenu *)menu forElement:(id)e userInfo:(id)u completionHandler:(void (^)(NSMenu *))answer {
    bool agent = self.agent_works;
    if (agent) [self agent_opened];
    answer(agent ? nil : menu);
}
- (void)webViewDidClose:(WKWebView *)w { wf_note(self, CLOSED, 0, 0, 0, 0, nil); }

// For the crypto keys that a page stores. Without an answer WebKit makes one and puts it into the keychain. This one is no secret: who can read the store on disk could read a file with a key too.
- (void)_webCryptoMasterKeyForWebView:(WKWebView *)w completionHandler:(void (^)(NSData *))answer { answer(key_of(self.store)); }

// A page that still answers ends by itself, and has time to hand over what it stored. Until then it still gets its answers here.
- (void)end {
    WKWebView *p = self.page; __block WKWebView *kept = p;
    for (NSString *k in self.watched_names) [p removeObserver:self forKeyPath:k];
    self.spent = true; self.later = nil;
    [self ends_asking];
    [self ends_acting];
    [self.pointer stop];
    [p stopLoading];
    [p pauseAllMediaPlaybackWithCompletionHandler:nil];
    [p removeFromSuperview];
    self.page = nil;
    flush(p.configuration.websiteDataStore);
    wf_js(p, @"", nil, nil, wf_world(), ^(id r, NSError *e) { kept = nil; });
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(LEAVES * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{ if (kept) wf_end_process(kept); kept = nil; self.then = nil; });
}
@end

// Since macOS 27.
@interface NSView (Gestures)
- (NSDraggingSession *)beginDraggingSessionWithItems:(NSArray<NSDraggingItem *> *)items gesture:(NSGestureRecognizer *)g source:(id<NSDraggingSource>)source;
@end

@implementation WFBrowser
- (void)setPicked:(bool)on { _picked = on; wf_deaf(self, self.picked || self.dragged); }
- (void)setDragged:(bool)on { _dragged = on; wf_deaf(self, self.picked || self.dragged); }
// The person gives the page the keys: then it may have them until they go elsewhere.
- (BOOL)becomeFirstResponder { BOOL yes = [super becomeFirstResponder]; if (yes) wf_keeps_keys(self, NO); return yes; }
- (BOOL)resignFirstResponder { BOOL yes = [super resignFirstResponder]; if (yes) wf_keeps_keys(self, YES); return yes; }
- (void)touch { [self.panel used_by_person]; self.panel.spent = false; [self goes_on]; }
- (void)goes_on { self.panel.touched = CACurrentMediaTime(); self.panel.answered = 0; [self.panel watch]; }
// The page gets each key first. WebKit sends one that the page left to the app again, and it is known by being the same: then it goes on to the menu bar and to `keyDown:`.
// Nothing here may send an event to the window or the app: that would never end.
- (bool)left:(NSEvent *)e { bool again = self.given == e || self.panel.hung; self.given = e; return again; }
- (BOOL)performKeyEquivalent:(NSEvent *)e {
    if (self.window.firstResponder != self) return NO;
    if (!(e.modifierFlags & NSEventModifierFlagCommand)) return [super performKeyEquivalent:e];
    [self touch];
    return [self left:e] ? NO : [super performKeyEquivalent:e];
}
- (void)keyDown:(NSEvent *)e {
    bool command = e.modifierFlags & NSEventModifierFlagCommand, escape = e.keyCode == 53;
    [self touch];
    if ((command || escape) && [self left:e] && [self.panel gives_back:e]) return;
    [super keyDown:e];
}
- (void)mouseDown:(NSEvent *)e { [self touch]; [super mouseDown:e]; }
- (void)mouseUp:(NSEvent *)e { [self goes_on]; [super mouseUp:e]; }
- (void)rightMouseDown:(NSEvent *)e { [self touch]; [super rightMouseDown:e]; }
- (void)otherMouseDown:(NSEvent *)e { [self touch]; [super otherMouseDown:e]; }
- (void)willOpenMenu:(NSMenu *)menu withEvent:(NSEvent *)e {
    [super willOpenMenu:menu withEvent:e];
    if (self.by_agent) { [menu removeAllItems]; return; }
    for (NSMenuItem *i in menu.itemArray.copy)
        if ([@[@"WKMenuItemIdentifierDownloadImage", @"WKMenuItemIdentifierDownloadLinkedFile", @"WKMenuItemIdentifierDownloadMedia"] containsObject:i.identifier]) [menu removeItem:i];
}
- (bool)by_agent { bool yes = self.owed || self.panel.agent_works; if (yes) [self.panel agent_opened]; return yes; }
// A drag of macOS follows the mouse of the person. So one that an agent began does not start, by none of the ways of WebKit, and the page hears that it is over.
- (NSDraggingSession *)beginDraggingSessionWithItems:(NSArray<NSDraggingItem *> *)items event:(NSEvent *)e source:(id<NSDraggingSource>)source {
    if (!self.by_agent) return [super beginDraggingSessionWithItems:items event:e source:source];
    [self no_drag:source];
    return (id _Nonnull)nil;
}
- (NSDraggingSession *)beginDraggingSessionWithItems:(NSArray<NSDraggingItem *> *)items gesture:(NSGestureRecognizer *)g source:(id<NSDraggingSource>)source {
    if (!self.by_agent) return [super beginDraggingSessionWithItems:items gesture:g source:source];
    [self no_drag:source];
    return (id _Nonnull)nil;
}
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
#pragma clang diagnostic ignored "-Wdeprecated-implementations"
- (void)dragImage:(NSImage *)image at:(NSPoint)at offset:(NSSize)offset event:(NSEvent *)e pasteboard:(NSPasteboard *)board source:(id)source slideBack:(BOOL)back {
    if (self.by_agent) [self no_drag:source]; else [super dragImage:image at:at offset:offset event:e pasteboard:board source:source slideBack:back];
}
#pragma clang diagnostic pop
- (void)no_drag:(id)source {
    dispatch_async(dispatch_get_main_queue(), ^{
        if ([source respondsToSelector:@selector(draggingSession:endedAtPoint:operation:)]) [source draggingSession:(id _Nonnull)nil endedAtPoint:NSEvent.mouseLocation operation:NSDragOperationNone];
        else if ([source respondsToSelector:@selector(draggedImage:endedAt:operation:)]) [source draggedImage:(id _Nonnull)nil endedAt:NSEvent.mouseLocation operation:NSDragOperationNone];
    });
}
@end

// Stores that go when nobody uses them any more, each with the mark of its last `forget`.
static NSMutableDictionary<NSString *, NSObject *> *leaving;

// Blood has no autorelease pool around its calls.
uint32_t webferatu_browse(uint64_t window, uint32_t n, const uint8_t *store, size_t store_len, const uint8_t *browser, size_t browser_len, const uint8_t *address, size_t len) { @autoreleasepool {
    NSWindow *w = (__bridge NSWindow *)blood_mac_nswindow(window); NSView *blood = nil;
    for (NSView *v in w.contentView.subviews) if ([v.className isEqual:@"UiMetalView"]) blood = v;
    NSString *name = wf_text(store, store_len);
    WKWebsiteDataStore *data = store_of(name);
    if (!blood || !data) return 0;
    WKWebViewConfiguration *c = [WKWebViewConfiguration new];
    c.processPool = pool();
    c.websiteDataStore = data;
    wf_keep_keys(data, key_of(name));
    [leaving removeObjectForKey:name];
    c.applicationNameForUserAgent = browser_len ? wf_text(browser, browser_len) : safari();
    c.preferences.tabFocusesLinks = YES;
    c.preferences.javaScriptCanOpenWindowsAutomatically = NO;
    c.mediaTypesRequiringUserActionForPlayback = WKAudiovisualMediaTypeAudio;
    wf_listen(c);
    NSArray *left = wf_leave_out(c.preferences, @[@"SpeechRecognitionEnabled", @"ScreenCaptureEnabled"]);
    WFPanel *s = [[WFPanel alloc] initAt:window n:n blood:blood];
    s.store = name;
    [s begin:c above:blood];
    if (left.count) wf_line(s, @"warn", [NSString stringWithFormat:@"webferatu: this macOS cannot turn off %@, so a page can make it ask you", [left componentsJoinedByString:@", "]]);
    if (len) [s load:wf_text(address, len)];
    return 1;
} }

void webferatu_go(uint64_t window, uint32_t n, uint32_t how, const uint8_t *address, size_t len) { @autoreleasepool {
    WFPlace *s = wf_find(window, n);
    if ([s isKindOfClass:WFPanel.class]) [(WFPanel *)s go:how to:wf_text(address, len)];
} }

void webferatu_forget(const uint8_t *store, size_t len) { @autoreleasepool {
    NSString *name = wf_text(store, len); WKWebsiteDataStore *s = store_of(name);
    wf_forgets(name);
    // The sign-ins at a server: WebKit has a name for them that it does not document.
    [s removeDataOfTypes:[WKWebsiteDataStore.allWebsiteDataTypes setByAddingObject:@"_WKWebsiteDataTypeCredentials"] modifiedSince:NSDate.distantPast completionHandler:^{ (void)s; }];
    if (!len) return;
    if (!leaving) leaving = [NSMutableDictionary new];
    NSObject *mark = leaving[name] = [NSObject new];
    // Its folder. A page that was closed just now still holds it, and while a panel does WebKit says no.
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)((LEAVES + 1) * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{
        if (leaving[name] != mark) return;
        [leaving removeObjectForKey:name];
        if (@available(macOS 14, *)) [WKWebsiteDataStore removeDataStoreForIdentifier:wf_store_id(name) completionHandler:^(NSError *e) {}];
    });
} }
