// One widget: where it stands, what it answers, and the calls from Blood.
#include "widget.h"
#import <QuartzCore/QuartzCore.h>
#include <signal.h>

extern void *blood_mac_nswindow(uint64_t host);

// The frame of a page before its first height: `100vh` means this.
enum { FIRST = 480 };
static const double ANSWERS_WITHIN = 5, WATCHES_FOR = 3;
static NSMutableArray<WFSlot *> *slots;

@interface WFFlipped : NSView @end
@implementation WFFlipped
- (BOOL)isFlipped { return YES; }
@end

// Before and after the page in the order of Tab: here the keys go back to Blood.
@interface WFEdge : NSView @end
@implementation WFEdge
- (BOOL)acceptsFirstResponder { return YES; }
- (BOOL)canBecomeKeyView { return YES; }
- (BOOL)becomeFirstResponder {
    NSView *v = self.superview;
    while (v && ![v isKindOfClass:WFSlot.class]) v = v.superview;
    dispatch_async(dispatch_get_main_queue(), ^{ [self.window makeFirstResponder:((WFSlot *)v).blood]; });
    return YES;
}
@end

@interface WFSlot () <WKNavigationDelegate, WKUIDelegate, WKScriptMessageHandler> @end

@implementation WFSlot
- (BOOL)isFlipped { return YES; }
- (bool)has_keys {
    NSResponder *f = self.window.firstResponder;
    return [f isKindOfClass:NSView.class] && [(NSView *)f isDescendantOf:self];
}
- (void)unfocus { if (self.has_keys) [self.window makeFirstResponder:self.blood]; }

// Up and down scrolls the page of Blood. Sideways goes to the widget if it is wider than its place.
- (NSView *)hitTest:(NSPoint)p {
    NSEvent *e = NSApp.currentEvent;
    if (e.type == NSEventTypeScrollWheel) {
        bool begins = e.phase == NSEventPhaseBegan || e.phase == NSEventPhaseMayBegin || (e.phase == NSEventPhaseNone && e.momentumPhase == NSEventPhaseNone);
        if (begins) self.sideways = self.wide > NSWidth(self.box.frame) + 1 && fabs(e.scrollingDeltaX) > fabs(e.scrollingDeltaY);
        if (!self.sideways) return nil;
    }
    return [super hitTest:p];
}

- (void)when_ready:(void (^)(void))f {
    if (self.dead) return;
    if (self.ready) { f(); [self watch]; } else [self.waiting addObject:f];
}

- (void)stop:(int)why {
    self.dead = true;
    [self unfocus];
    self.page.hidden = YES;
    wf_note(self, STOPPED, why, 0, 0, nil);
}

// A page is asked for an answer while it has something to do: after a load, a click, a key or a request.
- (void)watch {
    self.watched = CACurrentMediaTime();
    [self ask];
}
- (void)ask {
    if (self.asking || self.dead || !self.started) return;
    self.asking = true; self.asked = CACurrentMediaTime();
    __weak WFSlot *me = self;
    [self.page evaluateJavaScript:@"1" inFrame:nil inContentWorld:wf_world() completionHandler:^(id r, NSError *e) {
        WFSlot *s = me; if (!s || s.dead) return;
        s.asking = false;
        if (s.hung) { s.hung = false; wf_note(s, AWAKE, 0, 0, 0, nil); }
        if (CACurrentMediaTime() - s.watched < WATCHES_FOR) dispatch_after(dispatch_time(DISPATCH_TIME_NOW, NSEC_PER_SEC), dispatch_get_main_queue(), ^{ [me ask]; });
    }];
    double at = self.asked;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(ANSWERS_WITHIN * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{
        WFSlot *s = me;
        if (!s || s.dead || s.hung || !s.asking || s.asked != at) return;
        s.hung = true; [s unfocus];
        wf_note(s, STOPPED, HUNG, 0, 0, nil);
    });
}

- (void)userContentController:(WKUserContentController *)c didReceiveScriptMessage:(WKScriptMessage *)m {
    // A frame in the page can reach the handler too, but it is not the widget.
    if (self.dead || !m.frameInfo.isMainFrame) return;
    if ([m.name isEqual:@"size"]) {
        if ([m.body isEqual:@"ready"]) {
            self.ready = true;
            NSArray *all = self.waiting.copy; [self.waiting removeAllObjects];
            for (void (^f)(void) in all) f();
            [self watch];
        } else {
            NSArray<NSNumber *> *a = m.body;
            self.wide = a[1].doubleValue; self.sized = true;
            wf_note(self, SIZE, a[0].doubleValue, a[2].doubleValue, 0, nil);
        }
        return;
    }
    if (![m.body isKindOfClass:NSString.class]) return;
    NSString *s = m.body;
    if ([s hasPrefix:@"message:"]) { wf_note(self, MESSAGE, 0, 0, 0, [s substringFromIndex:8]); return; }
    for (NSString *level in @[@"log", @"info", @"warn", @"error", @"debug"])
        if ([s hasPrefix:[level stringByAppendingString:@":"]]) { wf_note(self, LINE, 0, 0, 0, s); return; }
}

// Sites with videos refuse a page without an address, and scripts expect a store. Nobody can own a name in `.invalid`.
// Not https: then the page could not reach a server on this computer.
static NSString *const ADDRESS = @"http://webferatu.invalid/";

- (void)link:(NSURL *)u {
    // A script can click too. Only a key or a click of a person a moment ago counts.
    bool person = CACurrentMediaTime() - self.touched < 1;
    bool plain = [@[@"http", @"https", @"mailto"] containsObject:u.scheme.lowercaseString ?: @""] && ![u.absoluteString hasPrefix:ADDRESS];
    if (person && plain) { self.touched = 0; wf_note(self, LINK, 0, 0, 0, u.absoluteString); }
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
    if (u.fragment && [u.absoluteString hasPrefix:[ADDRESS stringByAppendingString:@"#"]] && a.navigationType != WKNavigationTypeReload) return true;
    if (a.navigationType == WKNavigationTypeLinkActivated) [self link:u];
    else wf_line(self, @"warn", [NSString stringWithFormat:@"webferatu: a widget stays where it is, not: %@", u.absoluteString]);
    return false;
}
- (void)webView:(WKWebView *)w decidePolicyForNavigationAction:(WKNavigationAction *)a decisionHandler:(void (^)(WKNavigationActionPolicy))answer {
    answer([self may_go:a] ? WKNavigationActionPolicyAllow : WKNavigationActionPolicyCancel);
}
- (void)webView:(WKWebView *)w decidePolicyForNavigationResponse:(WKNavigationResponse *)r decisionHandler:(void (^)(WKNavigationResponsePolicy))answer {
    answer(r.canShowMIMEType ? WKNavigationResponsePolicyAllow : WKNavigationResponsePolicyCancel);
}
- (WKWebView *)webView:(WKWebView *)w createWebViewWithConfiguration:(WKWebViewConfiguration *)c forNavigationAction:(WKNavigationAction *)a windowFeatures:(WKWindowFeatures *)f {
    [self link:a.request.URL]; return nil;
}
- (void)webView:(WKWebView *)w requestMediaCapturePermissionForOrigin:(WKSecurityOrigin *)o initiatedByFrame:(WKFrameInfo *)f type:(WKMediaCaptureType)t decisionHandler:(void (^)(WKPermissionDecision))answer { answer(WKPermissionDecisionDeny); }
- (void)webView:(WKWebView *)w didCommitNavigation:(WKNavigation *)n { [self watch]; }
- (void)webViewWebContentProcessDidTerminate:(WKWebView *)w { if (!self.dead) [self stop:CRASHED]; }
@end

static WFSlot *find(uint64_t window, uint32_t n) {
    for (WFSlot *s in slots) if (s.window_id == window && s.n == n) return s;
    return nil;
}
static NSString *text(const uint8_t *s, size_t len) { return [[NSString alloc] initWithBytes:s length:len encoding:NSUTF8StringEncoding] ?: @""; }
static NSView *clipped(NSView *v) { v.wantsLayer = YES; v.layer.masksToBounds = YES; return v; }
static NSAppearance *look(uint32_t dark) { return [NSAppearance appearanceNamed:dark ? NSAppearanceNameDarkAqua : NSAppearanceNameAqua]; }

uint32_t webferatu_open(uint64_t window, uint32_t n, const uint8_t *page, size_t len, uint32_t network, uint32_t localhost, uint32_t dark) {
    NSWindow *w = (__bridge NSWindow *)blood_mac_nswindow(window);
    NSView *blood = nil;
    for (NSView *v in w.contentView.subviews) if ([v.className isEqual:@"UiMetalView"]) blood = v;
    if (!blood) return 0;
    if (!slots) slots = [NSMutableArray new];
    WFSlot *s = [WFSlot new];
    clipped(s).hidden = YES;
    s.window_id = window; s.n = n; s.blood = blood; s.online = network; s.local = localhost; s.waiting = [NSMutableArray new];
    WKWebViewConfiguration *c = wf_configuration(s);
    s.box = clipped([WFFlipped new]);
    s.page = [[WFPage alloc] initWithFrame:NSMakeRect(0, 0, 640, FIRST) configuration:c];
    s.page.slot = s; s.page.navigationDelegate = s; s.page.UIDelegate = s;
    s.page.allowsBackForwardNavigationGestures = NO; s.page.allowsMagnification = NO; s.page.allowsLinkPreview = NO;
    s.page.appearance = look(dark);
    [s.page setValue:@NO forKey:@"drawsBackground"];
    WFEdge *before = [WFEdge new], *after = [WFEdge new];
    [s.box addSubview:before]; [s.box addSubview:s.page]; [s.box addSubview:after];
    before.nextKeyView = s.page; s.page.nextKeyView = after;
    [s addSubview:s.box];
    [w.contentView addSubview:s positioned:NSWindowAbove relativeTo:blood];
    [slots addObject:s];
    NSString *html = text(page, len); __weak WFSlot *me = s;
    wf_guard(s.page.configuration, network, localhost, ^(bool ok) {
        if (!me || me.dead) return;
        if (ok) [me.page loadHTMLString:html baseURL:[NSURL URLWithString:ADDRESS]]; else [me stop:UNGUARDED];
    });
    return 1;
}

// WebKit leaves an endless page running after its view is gone, with a processor busy. Each widget has a process of its own.
static void end_process(WKWebView *page) {
    if (![page respondsToSelector:NSSelectorFromString(@"_webProcessIdentifier")]) return;
    pid_t p = [[page valueForKey:@"_webProcessIdentifier"] intValue];
    if (p > 1) kill(p, SIGKILL);
}

void webferatu_close(uint64_t window, uint32_t n) {
    wf_forget(window, n);
    WFSlot *s = find(window, n);
    if (!s) return;
    s.dead = true;
    [s unfocus];
    end_process(s.page);
    [s.page.configuration.userContentController removeAllScriptMessageHandlers];
    [s removeFromSuperview];
    [slots removeObjectIdenticalTo:s];
}

void webferatu_style(uint64_t window, uint32_t n, const uint8_t *css, size_t len, uint32_t dark) {
    WFSlot *s = find(window, n); NSString *sheet = text(css, len); __weak WFSlot *me = s;
    s.page.appearance = look(dark);
    [s when_ready:^{ [me.page callAsyncJavaScript:@"const s=document.getElementById('webferatu-theme');if(s)s.textContent=css" arguments:@{ @"css": sheet } inFrame:nil inContentWorld:wf_world() completionHandler:nil]; }];
}

static NSString *problem(NSError *e) { return e.userInfo[@"WKJavaScriptExceptionMessage"] ?: e.localizedDescription; }

void webferatu_tell(uint64_t window, uint32_t n, const uint8_t *json, size_t len) {
    WFSlot *s = find(window, n); NSString *value = text(json, len); __weak WFSlot *me = s;
    [s when_ready:^{
        [me.page callAsyncJavaScript:@"webferatu.onmessage?.(JSON.parse(value))" arguments:@{ @"value": value } inFrame:nil inContentWorld:WKContentWorld.pageWorld completionHandler:^(id r, NSError *e) { if (e && me && !me.dead) wf_line(me, @"error", problem(e)); }];
    }];
}

void webferatu_run(uint64_t window, uint32_t n, const uint8_t *script, size_t len, uint32_t ticket) {
    WFSlot *s = find(window, n); NSString *body = text(script, len); __weak WFSlot *me = s;
    [s when_ready:^{
        [me.page callAsyncJavaScript:body arguments:nil inFrame:nil inContentWorld:WKContentWorld.pageWorld completionHandler:^(id r, NSError *e) {
            if (!me || me.dead) return;
            id value = r ?: NSNull.null;
            NSData *json = !e && [NSJSONSerialization isValidJSONObject:@[value]] ? [NSJSONSerialization dataWithJSONObject:value options:NSJSONWritingFragmentsAllowed | NSJSONWritingWithoutEscapingSlashes error:nil] : nil;
            wf_note(me, ANSWER, ticket, json != nil, 0, json ? [[NSString alloc] initWithData:json encoding:NSUTF8StringEncoding] : e ? problem(e) : @"the answer is no JSON");
        }];
    }];
}

static NSRect rect(const Rect4 *r) { return NSMakeRect(r->x, r->y, r->w, r->h); }

void webferatu_place(uint64_t window, uint32_t n, const Rect4 *page, const Rect4 *shown, float radius, float zoom) {
    WFSlot *s = find(window, n); NSView *root = s.superview;
    if (!root) return;
    [CATransaction setDisableActions:YES];
    NSRect all = rect(page), show = rect(shown), at = show;
    if (!root.isFlipped) at.origin.y = NSHeight(root.bounds) - NSMaxY(show);
    if (!NSEqualRects(s.frame, at)) s.frame = at;
    NSRect box = NSOffsetRect(all, -show.origin.x, -show.origin.y);
    if (!NSEqualRects(s.box.frame, box)) s.box.frame = box;
    NSRect inside = NSMakeRect(0, 0, NSWidth(all), s.sized ? NSHeight(all) : FIRST);
    if (!NSEqualRects(s.page.frame, inside)) s.page.frame = inside;
    if (s.page.pageZoom != zoom) s.page.pageZoom = zoom;
    if (s.box.layer.cornerRadius != radius) s.box.layer.cornerRadius = radius;
    if (s.hidden) s.hidden = NO;
}

void webferatu_hide(uint64_t window, uint32_t n) {
    WFSlot *s = find(window, n);
    if (!s || s.hidden) return;
    [s unfocus];
    s.hidden = YES;
}

void webferatu_unfocus(uint64_t window) { for (WFSlot *s in slots) if (s.window_id == window) [s unfocus]; }
