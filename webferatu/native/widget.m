// One widget: where it stands, what it answers, and the calls from Blood.
#include "widget.h"
#import <QuartzCore/QuartzCore.h>
#include <signal.h>

extern void *blood_mac_nswindow(uint64_t host);

// The frame of a page before its first height.
enum { FIRST = 480 };
static const double ANSWERS_WITHIN = 5, SOON = 1, LATER = 5, STILL_AFTER = 30, RARELY = 60;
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
- (void)hide {
    if (self.hidden) return;
    [self unfocus];
    self.hidden = YES;
    [self.cover show:false now:false];
    wf_moved(self.window_id);
}
// Off the screen it still gets its width, so it has its height before it is seen.
- (void)stand:(NSRect)all shown:(NSRect)show {
    self.stands = all;
    if (self.room && !NSEqualSizes(self.superview.frame.size, all.size)) [self.room setContentSize:all.size];
    NSRect at = show;
    if (!self.superview.isFlipped) at.origin.y = NSHeight(self.superview.bounds) - NSMaxY(show);
    bool seen = !NSIsEmptyRect(show);
    if (seen && !NSEqualRects(self.frame, at)) { self.frame = at; wf_moved(self.window_id); }
    NSRect box = seen ? NSOffsetRect(all, -show.origin.x, -show.origin.y) : NSMakeRect(0, 0, NSWidth(all), NSHeight(all));
    if (!NSEqualRects(self.box.frame, box)) { self.box.frame = box; wf_moved(self.window_id); }
    NSRect inside = NSMakeRect(0, 0, NSWidth(all), self.sized ? NSHeight(all) : FIRST);
    if (!NSEqualRects(self.page.frame, inside)) self.page.frame = inside;
    // WebKit needs up to 0.1 s to paint a view that was hidden. So one near the screen is not hidden, only cut to nothing.
    NSRect around = NSInsetRect(self.superview.bounds, 0, -NSHeight(self.superview.bounds));
    if (!seen && !NSIntersectsRect(all, around)) { [self hide]; return; }
    if (!seen) { [self unfocus]; if (!NSIsEmptyRect(self.frame)) { self.frame = NSZeroRect; wf_moved(self.window_id); } }
    [self.cover show:true now:seen];
    if (self.hidden) { self.hidden = NO; wf_moved(self.window_id); [self watch]; }
}
- (void)unfocus { if (self.has_keys) [self.window makeFirstResponder:self.blood]; }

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

// Each page is asked for an answer: at once and a second after a load, a click, a key, a request or when it comes into view, then every 5 seconds.
// Each question costs processor time, so a page where nothing happened for 30 seconds is asked once a minute.
- (void)watch {
    self.watched = CACurrentMediaTime();
    [self ask];
}
- (void)talked {
    self.watched = CACurrentMediaTime();
    if (self.still) { self.still = false; [self ask_in:LATER]; }
}
- (void)ask_in:(double)seconds {
    __weak WFSlot *me = self; uint64_t turn = ++self.turn;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(seconds * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{ if (me.turn == turn) [me ask]; });
}
- (void)ask {
    if (self.asking || self.dead || !self.started) return;
    self.asking = true; self.asked = CACurrentMediaTime();
    __weak WFSlot *me = self;
    [self.page evaluateJavaScript:@"1" inFrame:nil inContentWorld:wf_world() completionHandler:^(id r, NSError *e) {
        WFSlot *s = me; if (!s || s.dead) return;
        s.asking = false;
        if (!s.answered) s.answered = CACurrentMediaTime();
        if (s.hung) { s.hung = false; wf_note(s, AWAKE, 0, 0, 0, 0, nil); }
        double quiet = CACurrentMediaTime() - s.watched;
        s.still = quiet >= STILL_AFTER;
        [s ask_in:quiet < SOON ? SOON : s.still ? RARELY : LATER];
    }];
    double at = self.asked;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(ANSWERS_WITHIN * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{
        WFSlot *s = me;
        if (!s || s.dead || s.hung || !s.asking || s.asked != at) return;
        s.hung = true; [s forget_held]; [s unfocus];
        wf_note(s, STOPPED, HUNG, 0, 0, 0, nil);
    });
}

- (void)userContentController:(WKUserContentController *)c didReceiveScriptMessage:(WKScriptMessage *)m {
    // A frame in the page can reach the handler too, but it is not the widget.
    if (self.dead || !m.frameInfo.isMainFrame) return;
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
    if ([m.name isEqual:@"select"]) { [self selected:m.body]; return; }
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
- (void)webView:(WKWebView *)w didCommitNavigation:(WKNavigation *)n { self.loaded = true; [self watch]; }
- (void)webViewWebContentProcessDidTerminate:(WKWebView *)w { if (!self.dead) [self stop:CRASHED]; }
@end

WFSlot *wf_find(uint64_t window, uint32_t n) {
    for (WFSlot *s in slots) if (s.window_id == window && s.n == n) return s;
    return nil;
}
NSArray<WFSlot *> *wf_slots(uint64_t window) {
    NSMutableArray<WFSlot *> *all = [NSMutableArray new];
    for (WFSlot *s in slots) if (s.window_id == window) [all addObject:s];
    return all;
}
static NSString *text(const uint8_t *s, size_t len) { return [[NSString alloc] initWithBytes:s length:len encoding:NSUTF8StringEncoding] ?: @""; }
static NSView *clipped(NSView *v) { v.wantsLayer = YES; v.layer.masksToBounds = YES; return v; }
static NSAppearance *look(uint32_t dark) { return [NSAppearance appearanceNamed:dark ? NSAppearanceNameDarkAqua : NSAppearanceNameAqua]; }

static bool can_end(WKWebView *page) { return [page respondsToSelector:NSSelectorFromString(@"_webProcessIdentifier")]; }

// Blood has no autorelease pool around its calls: without these a closed widget would stay in memory.
uint32_t webferatu_open(uint64_t window, uint32_t n, const uint8_t *page, size_t len, uint32_t network, uint32_t localhost, uint32_t dark, float room, float scale) { @autoreleasepool {
    NSWindow *w = room > 0 ? wf_room(room, scale) : (__bridge NSWindow *)blood_mac_nswindow(window);
    NSView *blood = nil;
    for (NSView *v in w.contentView.subviews) if ([v.className isEqual:@"UiMetalView"]) blood = v;
    if (!blood && room <= 0) return 0;
    if (!slots) slots = [NSMutableArray new];
    WFSlot *s = [WFSlot new], *gone = wf_find(window, n);
    clipped(s).hidden = YES;
    s.window_id = window; s.n = n; s.blood = blood; s.room = room > 0 ? (WFRoom *)w : nil; s.online = network; s.local = localhost; s.waiting = [NSMutableArray new];
    WKWebViewConfiguration *c = wf_configuration(s);
    s.box = clipped([WFFlipped new]);
    s.page = [[WFPage alloc] initWithFrame:NSMakeRect(0, 0, 640, FIRST) configuration:c];
    s.page.slot = s; s.page.navigationDelegate = s; s.page.UIDelegate = s;
    s.page.allowsBackForwardNavigationGestures = NO; s.page.allowsMagnification = NO; s.page.allowsLinkPreview = NO;
    s.page.appearance = look(dark);
    if ([s.page respondsToSelector:NSSelectorFromString(@"_setDrawsBackground:")]) [s.page setValue:@NO forKey:@"drawsBackground"];
    else s.page.underPageBackgroundColor = NSColor.clearColor;
    if (!can_end(s.page)) wf_line(s, @"warn", @"webferatu: this macOS does not let a widget end its process, so an endless page goes on after it is closed");
    WFEdge *before = [WFEdge new], *after = [WFEdge new];
    [s.box addSubview:before]; [s.box addSubview:s.page]; [s.box addSubview:after];
    before.nextKeyView = s.page; s.page.nextKeyView = after;
    [s addSubview:s.box];
    if (blood) [w.contentView addSubview:s positioned:NSWindowAbove relativeTo:blood]; else [w.contentView addSubview:s];
    if (gone.cover) { s.cover = gone.cover; [s.box addSubview:s.cover]; s.page.alphaValue = 0; }
    // What was done on the picture goes on with the new page.
    if (gone.held.count) { s.held = gone.held; s.used = s.eager = true; }
    s.late = gone.late; s.pressed = gone.pressed;
    if (gone && w.firstResponder == gone) [w makeFirstResponder:s.page];
    [gone removeFromSuperview];
    [slots removeObjectIdenticalTo:gone];
    [slots addObject:s];
    if (s.room || s.cover) wf_follow_loads(s);
    if (s.cover) wf_uncover_later(s);
    NSString *html = text(page, len); __weak WFSlot *me = s;
    NSArray *left = wf_guard(s.page.configuration, network, localhost, ^(bool ok) {
        if (!me || me.dead) return;
        if (ok) [me.page loadHTMLString:html baseURL:[NSURL URLWithString:ADDRESS]]; else [me stop:UNGUARDED];
    });
    if (left.count) wf_line(s, @"warn", [NSString stringWithFormat:@"webferatu: this macOS cannot turn off %@. Only a script hides what it has of these, and a page can get around that", [left componentsJoinedByString:@", "]]);
    return 1;
} }

// WebKit leaves an endless page running after its view is gone, with a processor busy. Each widget has a process of its own.
static void end_process(WKWebView *page) {
    if (!can_end(page)) return;
    pid_t p = [[page valueForKey:@"_webProcessIdentifier"] intValue];
    if (p > 1) kill(p, SIGKILL);
}

void wf_end_page(WFSlot *s) {
    end_process(s.page);
    [s.page.configuration.userContentController removeAllScriptMessageHandlers];
    [s.page removeFromSuperview];
    s.page = nil;
}

void webferatu_close(uint64_t window, uint32_t n) { @autoreleasepool {
    wf_forget(window, n);
    WFSlot *s = wf_find(window, n);
    if (!s) return;
    s.dead = true;
    [s unfocus];
    wf_end_page(s);
    [s removeFromSuperview];
    [s.room close];
    [slots removeObjectIdenticalTo:s];
} }

void webferatu_style(uint64_t window, uint32_t n, const uint8_t *css, size_t len, uint32_t dark) { @autoreleasepool {
    WFSlot *s = wf_find(window, n); NSString *sheet = text(css, len); __weak WFSlot *me = s;
    s.page.appearance = look(dark);
    // The picture has the old colors.
    [s uncover];
    [s when_ready:^{ [me.page callAsyncJavaScript:@"let s=document.getElementById('webferatu-theme');if(!s){s=document.createElement('style');s.id='webferatu-theme';document.head.prepend(s)}s.textContent=css" arguments:@{ @"css": sheet } inFrame:nil inContentWorld:wf_world() completionHandler:nil]; }];
} }

static NSString *problem(NSError *e) { return e.userInfo[@"WKJavaScriptExceptionMessage"] ?: e.localizedDescription; }

void webferatu_tell(uint64_t window, uint32_t n, const uint8_t *json, size_t len) { @autoreleasepool {
    WFSlot *s = wf_find(window, n); NSString *value = text(json, len); __weak WFSlot *me = s;
    [s when_ready:^{
        [me.page callAsyncJavaScript:@"webferatu.onmessage?.(JSON.parse(value))" arguments:@{ @"value": value } inFrame:nil inContentWorld:WKContentWorld.pageWorld completionHandler:^(id r, NSError *e) { if (e && me && !me.dead) wf_line(me, @"error", problem(e)); }];
    }];
} }

void webferatu_run(uint64_t window, uint32_t n, const uint8_t *script, size_t len, uint32_t ticket) { @autoreleasepool {
    WFSlot *s = wf_find(window, n); NSString *body = text(script, len); __weak WFSlot *me = s;
    [s when_ready:^{
        [me.page callAsyncJavaScript:body arguments:nil inFrame:nil inContentWorld:WKContentWorld.pageWorld completionHandler:^(id r, NSError *e) {
            if (!me || me.dead) return;
            id value = r ?: NSNull.null;
            NSData *json = !e && [NSJSONSerialization isValidJSONObject:@[value]] ? [NSJSONSerialization dataWithJSONObject:value options:NSJSONWritingFragmentsAllowed | NSJSONWritingWithoutEscapingSlashes error:nil] : nil;
            wf_note(me, ANSWER, ticket, json != nil, 0, 0, json ? [[NSString alloc] initWithData:json encoding:NSUTF8StringEncoding] : e ? problem(e) : @"the answer is no JSON");
        }];
    }];
} }

// `vh` in the page: without this it would follow the frame, which follows the page.
static void set_view(WKWebView *page, NSSize view) {
    SEL set = NSSelectorFromString(@"_setViewportSizeForCSSViewportUnits:");
    if ([page respondsToSelector:set]) ((void (*)(id, SEL, CGSize))[page methodForSelector:set])(page, set, view);
}

static NSRect rect(const Rect4 *r) { return NSMakeRect(r->x, r->y, r->w, r->h); }

static void place(WFSlot *s, const Rect4 *page, const Rect4 *shown, float radius, float zoom, float view) {
    if (!s.superview) return;
    [CATransaction setDisableActions:YES];
    [s stand:rect(page) shown:rect(shown)];
    NSSize size = NSMakeSize(page->w, view);
    if (!NSEqualSizes(s.view, size)) { s.view = size; set_view(s.page, size); }
    if (s.page.pageZoom != zoom) s.page.pageZoom = zoom;
    if (s.box.layer.cornerRadius != radius) s.box.layer.cornerRadius = radius;
}

void webferatu_place(uint64_t window, uint32_t n, const Rect4 *page, const Rect4 *shown, float radius, float zoom, float view) { @autoreleasepool {
    WFSlot *s = wf_find(window, n);
    if (!s.superview) return;
    Rect4 to = *page, part = *shown;
    bool moves = !NSEqualRects(s.asked_page, rect(page)) || !NSEqualRects(s.asked_part, rect(shown));
    s.asked_page = rect(page); s.asked_part = rect(shown);
    if (moves && wf_move_later(window, ^{ place(s, &to, &part, radius, zoom, view); })) return;
    place(s, page, shown, radius, zoom, view);
} }

void webferatu_hide(uint64_t window, uint32_t n) { @autoreleasepool { [wf_find(window, n) hide]; } }

void webferatu_unfocus(uint64_t window) { @autoreleasepool { for (WFSlot *s in slots) if (s.window_id == window) [s unfocus]; } }
