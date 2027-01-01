// One panel: a browser page that goes where the person leads it. Nothing of page.m or of `wf_guard` holds here.
#include "widget.h"
#import <CommonCrypto/CommonDigest.h>
#import <QuartzCore/QuartzCore.h>

extern void *blood_mac_nswindow(uint64_t host);

enum { LOAD = 0, BACK, FORWARD, RELOAD, STOP };
enum { NO_SERVER = 1, NO_NAME, OFFLINE, TIME_UP, BAD_CERTIFICATE, NOT_SECURE, BAD_ADDRESS, NO_PAGE, HALTED, OTHER };
// As long as WebKit itself takes what follows for the work of a click. After a close a page has `LEAVES` to answer, or its process is ended.
static const double CLICK = 5, LEAVES = 2;
// Blood counts its pages from 1 on. Those that a page opens are counted from here.
static uint32_t opened = 0x40000000;

@class WFPanel;
@interface WFBrowser : WKWebView
@property (nonatomic, weak) WFPanel *panel;
@property (nonatomic) NSEvent *given;
@end

@interface WFPanel : WFPlace <WKNavigationDelegate, WKUIDelegate>
// `asked`: the last address that the app gave. `lost`: one that nothing was loaded from.
@property (nonatomic) NSString *store, *why, *told, *asked, *lost;
@property (nonatomic) int trouble;
@property (nonatomic) bool soon;
// The load that counts: one that it ends also fails, but later.
@property (nonatomic) WKNavigation *now, *begun;
@property (nonatomic) bool halt;
// What follows when a hanging process has ended.
@property (nonatomic) void (^then)(void);
@end

static NSData *digest(NSString *s) {
    NSData *d = [s dataUsingEncoding:NSUTF8StringEncoding]; NSMutableData *out = [NSMutableData dataWithLength:CC_SHA256_DIGEST_LENGTH];
    CC_SHA256(d.bytes, (CC_LONG)d.length, out.mutableBytes);
    return out;
}
NSUUID *wf_store_id(NSString *name) { return [[NSUUID alloc] initWithUUIDBytes:digest([@"webferatu store " stringByAppendingString:name]).bytes]; }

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

static bool for_pages(NSURL *u) { return [@[@"http", @"https", @"about", @"data", @"blob"] containsObject:u.scheme.lowercaseString ?: @""]; }

@implementation WFPanel
- (void)begin:(WKWebViewConfiguration *)c above:(NSView *)blood {
    WFBrowser *p = [[WFBrowser alloc] initWithFrame:NSMakeRect(0, 0, 800, 600) configuration:c];
    p.panel = self; p.navigationDelegate = self; p.UIDelegate = self;
    p.allowsBackForwardNavigationGestures = YES; p.allowsMagnification = YES; p.allowsLinkPreview = NO;
    for (NSString *k in self.watched_names) [p addObserver:self forKeyPath:k options:0 context:NULL];
    [self hold_page:p];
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
    bool back = p.canGoBack || (self.trouble && p.backForwardList.currentItem);
    uint32_t can = (p.loading ? 1 : 0) | (back ? 2 : 0) | (p.canGoForward ? 4 : 0);
    NSString *title = self.trouble ? @"" : [p.title ?: @"" stringByReplacingOccurrencesOfString:@"\n" withString:@" "];
    NSString *text = [NSString stringWithFormat:@"%@\n%@\n%@", self.lost ?: p.URL.absoluteString ?: @"", title, self.why ?: @""];
    NSString *all = [NSString stringWithFormat:@"%u %d %@", can, self.trouble, text];
    if ([all isEqual:self.told]) return;
    self.told = all;
    wf_note(self, PAGE, can, self.trouble, 0, 0, text);
}
// The page before would stand under an address that is not its own.
- (void)fails:(int)trouble at:(NSString *)address why:(NSString *)why {
    self.trouble = trouble; self.lost = address; self.why = why;
    [self unfocus];
    self.page.hidden = YES;
    [self changed];
}
- (void)clear { self.trouble = 0; self.lost = nil; self.why = nil; [self changed]; }

- (void)load:(NSString *)address {
    NSURL *u = [NSURL URLWithString:address];
    if (!u || !for_pages(u)) { [self.page stopLoading]; [self fails:BAD_ADDRESS at:address why:nil]; return; }
    [self clear];
    self.asked = address;
    self.now = [self.page loadRequest:[NSURLRequest requestWithURL:u]];
}
- (void)go:(uint32_t)how to:(NSString *)address {
    WKWebView *p = self.page; __weak WFPanel *me = self;
    self.touched = 0; self.halt = false;
    if (self.hung && how != STOP && wf_kill(p)) { self.then = ^{ [me go:how to:address]; }; return; }
    if (how == LOAD) [self load:address];
    // Stopped before it has begun, a load would count as loading for ever. So that waits for its begin.
    else if (how == STOP) { self.halt = p.loading && self.now != self.begun; if (!self.halt) [p stopLoading]; }
    else if (how == RELOAD && self.lost) [self load:self.lost];
    else if (how == RELOAD) self.now = [p reload];
    else if (how == FORWARD) self.now = [p goForward];
    // The page that failed is not in the list of WebKit: the one before it is still there.
    else if (self.trouble && p.backForwardList.currentItem) { [self clear]; p.hidden = NO; [self changed]; }
    else self.now = [p goBack];
}
- (bool)by_person { return CACurrentMediaTime() - self.touched < CLICK; }

- (void)webView:(WKWebView *)w decidePolicyForNavigationAction:(WKNavigationAction *)a decisionHandler:(void (^)(WKNavigationActionPolicy))answer {
    NSURL *u = a.request.URL;
    bool page = for_pages(u) && !self.gone, file = a.shouldPerformDownload;
    answer(page && !file ? WKNavigationActionPolicyAllow : WKNavigationActionPolicyCancel);
    if (file) wf_line(self, @"warn", [NSString stringWithFormat:@"webferatu: downloads are not possible yet: %@", u.absoluteString]);
    else if (!page && self.by_person) { self.touched = 0; wf_note(self, LINK, 0, 0, 0, 0, u.absoluteString); }
    else if (!page) wf_line(self, @"warn", [NSString stringWithFormat:@"webferatu: not opened: %@", u.absoluteString]);
}
- (void)webView:(WKWebView *)w decidePolicyForNavigationResponse:(WKNavigationResponse *)r decisionHandler:(void (^)(WKNavigationResponsePolicy))answer {
    answer(r.canShowMIMEType ? WKNavigationResponsePolicyAllow : WKNavigationResponsePolicyCancel);
    if (!r.canShowMIMEType) wf_line(self, @"warn", [NSString stringWithFormat:@"webferatu: downloads are not possible yet: %@", r.response.URL.absoluteString]);
}
- (void)webView:(WKWebView *)w didStartProvisionalNavigation:(WKNavigation *)n {
    self.now = self.begun = n;
    if (self.halt) { self.halt = false; [w stopLoading]; }
}
- (void)webView:(WKWebView *)w didCommitNavigation:(WKNavigation *)n { [self clear]; w.hidden = NO; [self watch]; }
- (void)webView:(WKWebView *)w didFinishNavigation:(WKNavigation *)n { flush(w.configuration.websiteDataStore); [self watch]; }
- (void)webView:(WKWebView *)w didFailProvisionalNavigation:(WKNavigation *)n withError:(NSError *)e {
    int trouble = trouble_of(e);
    // Where a page is, a load that was stopped or became a download changes nothing.
    bool stays = w.backForwardList.currentItem && !w.hidden;
    if (n != self.now || ((trouble == HALTED || trouble == NO_PAGE) && stays)) return;
    [self fails:trouble at:[e.userInfo[NSURLErrorFailingURLErrorKey] absoluteString] ?: self.asked why:trouble == OTHER ? e.localizedDescription : nil];
}
- (void)webViewWebContentProcessDidTerminate:(WKWebView *)w {
    self.asking = self.hung = false;
    if (self.then) { void (^then)(void) = self.then; self.then = nil; then(); return; }
    [self unfocus];
    w.hidden = YES;
    wf_note(self, STOPPED, CRASHED, 0, 0, 0, nil);
}

// A page gets one new window for a click, as a blocker of popups allows. It must be of this configuration, or the two could not talk.
- (WKWebView *)webView:(WKWebView *)w createWebViewWithConfiguration:(WKWebViewConfiguration *)c forNavigationAction:(WKNavigationAction *)a windowFeatures:(WKWindowFeatures *)f {
    if (!self.by_person) { wf_line(self, @"warn", [NSString stringWithFormat:@"webferatu: no new window without a click: %@", a.request.URL.absoluteString]); return nil; }
    self.touched = 0;
    WFPanel *s = [[WFPanel alloc] initAt:self.window_id n:opened++ blood:self.blood];
    s.store = self.store;
    [s begin:c above:self.blood];
    wf_note(s, OPENED, self.n, 0, 0, 0, nil);
    return s.page;
}
- (void)webViewDidClose:(WKWebView *)w { wf_note(self, CLOSED, 0, 0, 0, 0, nil); }

// Each of these would show something of macOS, or look into the keychain. Until the app can be asked, the answer is no.
- (void)webView:(WKWebView *)w requestMediaCapturePermissionForOrigin:(WKSecurityOrigin *)o initiatedByFrame:(WKFrameInfo *)f type:(WKMediaCaptureType)t decisionHandler:(void (^)(WKPermissionDecision))answer { answer(WKPermissionDecisionDeny); }
- (void)_webView:(WKWebView *)w requestGeolocationPermissionForOrigin:(WKSecurityOrigin *)o initiatedByFrame:(WKFrameInfo *)f decisionHandler:(void (^)(WKPermissionDecision))answer { answer(WKPermissionDecisionDeny); }
- (void)webView:(WKWebView *)w runOpenPanelWithParameters:(WKOpenPanelParameters *)p initiatedByFrame:(WKFrameInfo *)f completionHandler:(void (^)(NSArray<NSURL *> *))answer { answer(nil); }
- (void)webView:(WKWebView *)w didReceiveAuthenticationChallenge:(NSURLAuthenticationChallenge *)c completionHandler:(void (^)(NSURLSessionAuthChallengeDisposition, NSURLCredential *))answer {
    bool server = [c.protectionSpace.authenticationMethod isEqual:NSURLAuthenticationMethodServerTrust];
    answer(server ? NSURLSessionAuthChallengePerformDefaultHandling : NSURLSessionAuthChallengeRejectProtectionSpace, nil);
}
// For the crypto keys that a page stores. Without an answer WebKit makes one and puts it into the keychain. This one is no secret: who can read the store on disk could read a file with a key too.
- (void)_webCryptoMasterKeyForWebView:(WKWebView *)w completionHandler:(void (^)(NSData *))answer {
    answer([digest([@"webferatu key " stringByAppendingString:self.store]) subdataWithRange:NSMakeRange(0, 16)]);
}

// A page that still answers ends by itself, and has time to hand over what it stored. Until then it still gets its answers here.
- (void)end {
    WKWebView *p = self.page; __block WKWebView *kept = p;
    for (NSString *k in self.watched_names) [p removeObserver:self forKeyPath:k];
    self.touched = 0;
    [p stopLoading];
    [p pauseAllMediaPlaybackWithCompletionHandler:nil];
    [p removeFromSuperview];
    self.page = nil;
    flush(p.configuration.websiteDataStore);
    [p evaluateJavaScript:@"1" completionHandler:^(id r, NSError *e) { kept = nil; }];
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(LEAVES * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{ if (kept) wf_end_process(kept); kept = nil; self.then = nil; });
}
@end

@implementation WFBrowser
- (void)touch { self.panel.touched = CACurrentMediaTime(); self.panel.answered = 0; [self.panel watch]; }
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
- (void)mouseUp:(NSEvent *)e { [self touch]; [super mouseUp:e]; }
- (void)rightMouseDown:(NSEvent *)e { [self touch]; [super rightMouseDown:e]; }
- (void)otherMouseDown:(NSEvent *)e { [self touch]; [super otherMouseDown:e]; }
- (void)willOpenMenu:(NSMenu *)menu withEvent:(NSEvent *)e {
    [super willOpenMenu:menu withEvent:e];
    for (NSMenuItem *i in menu.itemArray.copy)
        if ([@[@"WKMenuItemIdentifierDownloadImage", @"WKMenuItemIdentifierDownloadLinkedFile", @"WKMenuItemIdentifierDownloadMedia"] containsObject:i.identifier]) [menu removeItem:i];
}
@end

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
    c.applicationNameForUserAgent = browser_len ? wf_text(browser, browser_len) : safari();
    c.preferences.tabFocusesLinks = YES;
    c.preferences.javaScriptCanOpenWindowsAutomatically = NO;
    c.mediaTypesRequiringUserActionForPlayback = WKAudiovisualMediaTypeAudio;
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
    WKWebsiteDataStore *s = store_of(wf_text(store, len));
    [s removeDataOfTypes:WKWebsiteDataStore.allWebsiteDataTypes modifiedSince:NSDate.distantPast completionHandler:^{ (void)s; }];
} }
