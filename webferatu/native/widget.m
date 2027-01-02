// One widget: its size, what it tells, where it may go, and the calls from Blood.
#include "widget.h"
#import <QuartzCore/QuartzCore.h>

extern void *blood_mac_nswindow(uint64_t host);

// The frame of a page before its first height.
enum { FIRST = 480 };

@interface WFSlot () <WKNavigationDelegate, WKUIDelegate, WKScriptMessageHandler> @end

@implementation WFSlot
@dynamic page;
- (void)hide {
    if (self.hidden) return;
    [super hide];
    [self.cover show:false now:false];
}
// Off the screen it still gets its width, so it has its height before it is seen.
- (void)stand:(NSRect)all shown:(NSRect)show {
    if (self.room && !NSEqualSizes(self.superview.frame.size, all.size)) [self.room setContentSize:all.size];
    [super stand:all shown:show];
    bool seen = !NSIsEmptyRect(show);
    NSRect inside = NSMakeRect(0, 0, NSWidth(all), self.sized ? NSHeight(all) : FIRST);
    if (!NSEqualRects(self.page.frame, inside)) self.page.frame = inside;
    // WebKit needs up to 0.1 s to paint a view that was hidden. So one near the screen is not hidden, only cut to nothing.
    NSRect around = NSInsetRect(self.superview.bounds, 0, -NSHeight(self.superview.bounds));
    if (!seen && !NSIntersectsRect(all, around)) { [self hide]; return; }
    if (!seen) { [self unfocus]; if (!NSIsEmptyRect(self.frame)) { self.frame = NSZeroRect; wf_moved(self.window_id); } }
    [self.cover show:true now:seen];
    if (self.hidden) { self.hidden = NO; wf_moved(self.window_id); [self watch]; }
}
- (void)hangs { [self forget_held]; [super hangs]; }
- (void)end { wf_end_page(self); [self removeFromSuperview]; [self.room close]; }
// `vh` in the page: without this it would follow the frame, which follows the page.
- (void)see:(NSSize)size {
    SEL set = NSSelectorFromString(@"_setViewportSizeForCSSViewportUnits:");
    if (NSEqualSizes(self.view, size)) return;
    self.view = size;
    if ([self.page respondsToSelector:set]) ((void (*)(id, SEL, CGSize))[self.page methodForSelector:set])(self.page, set, size);
}

// Up and down scrolls the page of Blood. Sideways goes to the widget if it is wider than its place.
- (NSView *)hitTest:(NSPoint)p {
    NSEvent *e = NSApp.currentEvent;
    if (e.type == NSEventTypeScrollWheel) {
        bool begins = e.phase == NSEventPhaseBegan || e.phase == NSEventPhaseMayBegin || (e.phase == NSEventPhaseNone && e.momentumPhase == NSEventPhaseNone);
        if (begins) self.sideways = self.wide > NSWidth(self.box.frame) + 1 && fabs(e.scrollingDeltaX) > fabs(e.scrollingDeltaY);
        if (!self.sideways || !self.page) return nil;
        [self used_by_person];
    }
    NSView *to = [super hitTest:p];
    return to && !self.page && self.cover ? self : to;
}

- (void)when_ready:(void (^)(void))f {
    if (self.dead) return;
    if (self.ready) { f(); [self watch]; } else [self.waiting addObject:f];
}

- (void)stop:(int)why {
    self.dead = true;
    [self forget_held];
    [self uncover];
    [self unfocus];
    self.page.hidden = YES;
    wf_note(self, STOPPED, why, 0, 0, 0, nil);
}

- (void)userContentController:(WKUserContentController *)c didReceiveScriptMessage:(WKScriptMessage *)m {
    if (self.dead) return;
    // Only our own script can call this one, in the page and in each frame.
    if ([m.name isEqual:@"select"]) { if (m.frameInfo.isMainFrame) [self talked]; [self selected:m.body in:m.frameInfo]; return; }
    // A frame in the page can reach the handler too, but it is not the widget.
    if (!m.frameInfo.isMainFrame) return;
    [self talked];
    if ([m.name isEqual:@"size"]) {
        if ([m.body isEqual:@"ready"]) {
            self.ready = true;
            NSArray *all = self.waiting.copy; [self.waiting removeAllObjects];
            for (void (^f)(void) in all) f();
            if (self.eager) [self uncover];
            [self pass_on];
            [self watch];
        } else {
            NSArray<NSNumber *> *a = m.body;
            self.wide = a[1].doubleValue;
            // A page has no height while its scripts still load. One that asks for the height of its window then must get the whole frame.
            if (a[0].doubleValue > 0) self.sized = true;
            [self tell_size:a];
        }
        return;
    }
    if ([m.name isEqual:@"used"]) { [self used_by_person]; return; }
    if (![m.body isKindOfClass:NSString.class]) return;
    NSString *s = m.body;
    if ([s hasPrefix:@"message:"]) { wf_note(self, MESSAGE, 0, 0, 0, 0, [s substringFromIndex:8]); return; }
    if ([s hasPrefix:@"saved:"]) {
        NSString *json = [s substringFromIndex:6];
        if (wf_too_long(json)) [self not_saved:@"the value is longer than 1 MB"]; else wf_note(self, SAVED, 0, 0, 0, 0, json);
        return;
    }
    if ([s hasPrefix:@"unsaved:"]) { [self not_saved:[s substringFromIndex:8]]; return; }
    if ([s hasPrefix:@"error:not loaded: "]) { wf_missing(self, [s substringFromIndex:18]); return; }
    for (NSString *level in @[@"log", @"info", @"warn", @"error", @"debug"])
        if ([s hasPrefix:[level stringByAppendingString:@":"]]) { wf_note(self, LINE, 0, 0, 0, 0, s); return; }
}

// Sites with videos refuse a page without an address, and scripts expect a store and a secure context.
// `.localhost` gives that, and unlike https it lets the page reach servers on this computer. A block list keeps the name itself from all servers.
static NSString *const ADDRESS = @"http://webferatu.localhost/";
static NSString *without_fragment(NSURL *u) { return [u.absoluteString componentsSeparatedByString:@"#"].firstObject; }

- (void)link:(NSURL *)u {
    // A script can click too. Only a key or a click of a person a moment ago counts.
    bool person = CACurrentMediaTime() - self.touched < 1;
    bool plain = [@[@"http", @"https", @"mailto"] containsObject:u.scheme.lowercaseString ?: @""] && ![u.absoluteString hasPrefix:ADDRESS];
    if (person && plain) { self.touched = 0; wf_note(self, LINK, 0, 0, 0, 0, u.absoluteString); }
    else wf_line(self, @"warn", [NSString stringWithFormat:@"webferatu: not opened: %@", u.absoluteString]);
}

- (bool)may_go:(WKNavigationAction *)a {
    NSURL *u = a.request.URL;
    if (a.shouldPerformDownload) { wf_line(self, @"warn", @"webferatu: downloads are not possible"); return false; }
    if (!a.targetFrame) { [self link:u]; return false; }
    if (!a.targetFrame.isMainFrame) {
        NSString *s = u.scheme.lowercaseString ?: @"";
        if ([@[@"about", @"data", @"blob"] containsObject:s]) return true;
        return [@[@"http", @"https"] containsObject:s] && self.online && (self.local || !wf_is_local(u));
    }
    if (!self.started) { self.started = true; return true; }
    // A jump inside the page loads nothing. When a script has just changed the address, only the frame that asks knows the new one.
    NSURL *now = a.sourceFrame.isMainFrame ? a.sourceFrame.request.URL : nil;
    bool here = [without_fragment(u) isEqual:without_fragment(self.page.URL)] || (now && [without_fragment(u) isEqual:without_fragment(now)]);
    bool plain = a.navigationType == WKNavigationTypeOther || a.navigationType == WKNavigationTypeLinkActivated;
    if (plain && u.fragment && [a.request.HTTPMethod isEqual:@"GET"] && here) return true;
    if (a.navigationType == WKNavigationTypeLinkActivated) [self link:u];
    else wf_line(self, @"warn", [NSString stringWithFormat:@"webferatu: a widget stays at %@, not: %@", self.page.URL.absoluteString, u.absoluteString]);
    return false;
}
- (void)webView:(WKWebView *)w decidePolicyForNavigationAction:(WKNavigationAction *)a decisionHandler:(void (^)(WKNavigationActionPolicy))answer {
    answer([self may_go:a] ? WKNavigationActionPolicyAllow : WKNavigationActionPolicyCancel);
}
- (void)webView:(WKWebView *)w decidePolicyForNavigationResponse:(WKNavigationResponse *)r decisionHandler:(void (^)(WKNavigationResponsePolicy))answer {
    // The page loads once. No answer of a server replaces it, however it was asked for.
    answer(!(r.forMainFrame && self.loaded) && r.canShowMIMEType ? WKNavigationResponsePolicyAllow : WKNavigationResponsePolicyCancel);
}
- (WKWebView *)webView:(WKWebView *)w createWebViewWithConfiguration:(WKWebViewConfiguration *)c forNavigationAction:(WKNavigationAction *)a windowFeatures:(WKWindowFeatures *)f {
    [self link:a.request.URL]; return nil;
}
- (void)webView:(WKWebView *)w requestMediaCapturePermissionForOrigin:(WKSecurityOrigin *)o initiatedByFrame:(WKFrameInfo *)f type:(WKMediaCaptureType)t decisionHandler:(void (^)(WKPermissionDecision))answer { answer(WKPermissionDecisionDeny); }
// With it WebKit locks a key that a page stores or copies. Without an answer WebKit makes one and puts it into the login keychain of the person.
- (NSData *)secret {
    if (!_secret) { NSMutableData *d = [NSMutableData dataWithLength:16]; arc4random_buf(d.mutableBytes, d.length); _secret = d; }
    return _secret;
}
- (void)_webCryptoMasterKeyForWebView:(WKWebView *)w completionHandler:(void (^)(NSData *))answer {
    answer(self.secret);
}
- (void)webView:(WKWebView *)w didCommitNavigation:(WKNavigation *)n { self.loaded = true; [self watch]; }
- (void)webViewWebContentProcessDidTerminate:(WKWebView *)w { if (!self.dead) [self stop:CRASHED]; }
@end

WFSlot *wf_widget(uint64_t window, uint32_t n) { WFPlace *s = wf_find(window, n); return [s isKindOfClass:WFSlot.class] ? (WFSlot *)s : nil; }
static NSAppearance *look(uint32_t dark) { return [NSAppearance appearanceNamed:dark ? NSAppearanceNameDarkAqua : NSAppearanceNameAqua]; }

// Blood has no autorelease pool around its calls: without these a closed widget would stay in memory.
uint32_t webferatu_open(uint64_t window, uint32_t n, const uint8_t *page, size_t len, uint32_t network, uint32_t localhost, uint32_t dark, float room, float scale) { @autoreleasepool {
    NSWindow *w = room > 0 ? wf_room(room, scale) : (__bridge NSWindow *)blood_mac_nswindow(window);
    NSView *blood = nil;
    for (NSView *v in w.contentView.subviews) if ([v.className isEqual:@"UiMetalView"]) blood = v;
    if (!blood && room <= 0) return 0;
    WFSlot *s = [[WFSlot alloc] initAt:window n:n blood:blood], *gone = wf_widget(window, n);
    s.room = room > 0 ? (WFRoom *)w : nil; s.online = network; s.local = localhost; s.waiting = [NSMutableArray new];
    WKWebViewConfiguration *c = wf_configuration(s);
    [s hold_page:[[WFPage alloc] initWithFrame:NSMakeRect(0, 0, 640, FIRST) configuration:c]];
    wf_keeps_keys(s.page, YES);
    s.page.slot = s; s.page.navigationDelegate = s; s.page.UIDelegate = s;
    s.page.allowsBackForwardNavigationGestures = NO; s.page.allowsMagnification = NO; s.page.allowsLinkPreview = NO;
    s.page.appearance = look(dark);
    if ([s.page respondsToSelector:NSSelectorFromString(@"_setDrawsBackground:")]) [s.page setValue:@NO forKey:@"drawsBackground"];
    else s.page.underPageBackgroundColor = NSColor.clearColor;
    if (!wf_can_end(s.page)) wf_line(s, @"warn", @"webferatu: this macOS does not let a widget end its process, so an endless page goes on after it is closed");
    if (blood) [w.contentView addSubview:s positioned:NSWindowAbove relativeTo:blood]; else [w.contentView addSubview:s];
    if (gone.cover) { s.cover = gone.cover; [s.box addSubview:s.cover]; s.page.alphaValue = 0; }
    // What was done on the picture goes on with the new page.
    if (gone.held.count) { s.held = gone.held; s.used = s.eager = true; }
    s.late = gone.late; s.pressed = gone.pressed;
    if (gone && w.firstResponder == gone) [w makeFirstResponder:s.page];
    wf_remove(gone);
    wf_add(s);
    if (s.room || s.cover) wf_follow_loads(s);
    if (s.cover) wf_uncover_later(s);
    NSString *html = wf_text(page, len); __weak WFSlot *me = s;
    NSArray *left = wf_guard(s.page.configuration, network, localhost, ^(bool ok) {
        if (!me || me.dead) return;
        if (ok) [me.page loadHTMLString:html baseURL:[NSURL URLWithString:ADDRESS]]; else [me stop:UNGUARDED];
    });
    if (left.count) wf_line(s, @"warn", [NSString stringWithFormat:@"webferatu: this macOS cannot turn off %@. Only a script hides what it has of these, and a page can get around that", [left componentsJoinedByString:@", "]]);
    return 1;
} }

// Each widget has a process of its own.
void wf_end_page(WFSlot *s) {
    wf_end_process(s.page);
    [s.page.configuration.userContentController removeAllScriptMessageHandlers];
    [s.page removeFromSuperview];
    s.page = nil;
}

void webferatu_style(uint64_t window, uint32_t n, const uint8_t *css, size_t len, uint32_t dark) { @autoreleasepool {
    WFSlot *s = wf_widget(window, n); NSString *sheet = wf_text(css, len); __weak WFSlot *me = s;
    s.page.appearance = look(dark);
    // The picture has the old colors.
    [s uncover];
    [s when_ready:^{ wf_js(me.page, @"let s=document.getElementById('webferatu-theme');if(!s){s=document.createElement('style');s.id='webferatu-theme';document.head.prepend(s)}s.textContent=css", @{ @"css": sheet }, nil, wf_world(), nil); }];
} }

void webferatu_tell(uint64_t window, uint32_t n, const uint8_t *json, size_t len) { @autoreleasepool {
    WFSlot *s = wf_widget(window, n); NSString *value = wf_text(json, len); __weak WFSlot *me = s;
    [s when_ready:^{
        wf_js(me.page, @"webferatu.onmessage?.(JSON.parse(value))", @{ @"value": value }, nil, WKContentWorld.pageWorld, ^(id r, NSError *e) { if (e && me && !me.dead) wf_line(me, @"error", wf_problem(e)); });
    }];
} }
