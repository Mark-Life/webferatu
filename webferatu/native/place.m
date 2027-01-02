// A page in the empty place that `ui` keeps: where it stands, who has the keys, and if it still answers.
#include "widget.h"
#import <QuartzCore/QuartzCore.h>
#include <signal.h>

static const double ANSWERS_WITHIN = 5, SOON = 1, LATER = 5, STILL_AFTER = 30, RARELY = 60, FOLLOWED = 0.3;
static NSMutableArray<WFPlace *> *slots;

// The color behind the whole page, in numbers. The one of `html` wins over that of `body`.
static NSString *const GROUND_JS =
    @"const c=Document.prototype.createElement.call(document,'canvas').getContext('2d',{willReadFrequently:true});"
     "for(const e of [document.documentElement,document.body]){if(!e)continue;c.clearRect(0,0,1,1);c.fillStyle=getComputedStyle(e).backgroundColor;c.fillRect(0,0,1,1);const now=[...c.getImageData(0,0,1,1).data];if(now[3])return now}return null";

@interface WFFlipped : NSView @end
@implementation WFFlipped
- (BOOL)isFlipped { return YES; }
@end

// Before and after the page in the order of Tab: here the keys go back to Blood. `left`: the page had them. An agent can press Tab in a page that has none.
@interface WFEdge : NSView
@property (nonatomic, weak) WFPlace *place;
@property (nonatomic) bool left;
@end
@implementation WFEdge
- (BOOL)acceptsFirstResponder { return YES; }
- (BOOL)canBecomeKeyView { self.left = self.place.page && self.window.firstResponder == self.place.page; return YES; }
- (BOOL)becomeFirstResponder {
    WFPlace *p = self.place;
    if (self.left) wf_note(p, LEFT, self == p.before, 0, 0, 0, nil);
    self.left = false;
    dispatch_async(dispatch_get_main_queue(), ^{ [self.window makeFirstResponder:p.blood]; });
    return YES;
}
@end

static void clip(NSView *v) { v.wantsLayer = YES; v.layer.masksToBounds = YES; }

@implementation WFPlace
- (instancetype)initAt:(uint64_t)window n:(uint32_t)n blood:(NSView *)blood {
    if (!(self = [super initWithFrame:NSZeroRect])) return nil;
    clip(self); self.hidden = YES;
    self.window_id = window; self.n = n; self.blood = blood;
    self.box = [WFFlipped new]; clip(self.box);
    [self addSubview:self.box];
    return self;
}
- (void)hold_page:(WKWebView *)page {
    self.page = page;
    WFEdge *before = [WFEdge new], *after = [WFEdge new];
    before.place = after.place = self; self.before = before; self.after = after;
    [self.box addSubview:before]; [self.box addSubview:page]; [self.box addSubview:after];
    before.nextKeyView = page; page.nextKeyView = after;
}
- (BOOL)isFlipped { return YES; }
- (void)enter:(bool)back {
    if (self.hidden || self.dead || self.hung || self.page.hidden) return;
    if (!self.page) { if (self.acceptsFirstResponder) [self.window makeFirstResponder:self]; }
    else if (back) [self.window selectKeyViewPrecedingView:self.after];
    else [self.window selectKeyViewFollowingView:self.before];
}
- (bool)has_keys {
    NSResponder *f = self.window.firstResponder;
    return [f isKindOfClass:NSView.class] && [(NSView *)f isDescendantOf:self];
}
- (void)unfocus { if (self.has_keys) [self.window makeFirstResponder:self.blood]; }
- (void)hide {
    if (self.hidden) return;
    [self unfocus];
    self.hidden = YES;
    wf_moved(self.window_id);
}
- (void)stand:(NSRect)all shown:(NSRect)show {
    self.stands = all;
    NSRect at = show;
    if (!self.superview.isFlipped) at.origin.y = NSHeight(self.superview.bounds) - NSMaxY(show);
    bool seen = !NSIsEmptyRect(show);
    if (seen && !NSEqualRects(self.frame, at)) { self.frame = at; wf_moved(self.window_id); }
    NSRect box = seen ? NSOffsetRect(all, -show.origin.x, -show.origin.y) : NSMakeRect(0, 0, NSWidth(all), NSHeight(all));
    if (!NSEqualRects(self.box.frame, box)) { self.box.frame = box; wf_moved(self.window_id); }
}
// A page draws its new width a little later than its box has it. Until then the box shows the same color, if the page has one that hides what is behind it.
- (void)show_ground {
    __weak WFPlace *me = self; uint64_t turn = ++self.grounds;
    wf_js(self.page, GROUND_JS, nil, nil, wf_world(), ^(id c, NSError *e) {
        if (me.grounds != turn || ![c isKindOfClass:NSArray.class] || [c[3] intValue] < 255) return;
        me.box.layer.backgroundColor = [NSColor colorWithSRGBRed:[c[0] doubleValue] / 255 green:[c[1] doubleValue] / 255 blue:[c[2] doubleValue] / 255 alpha:1].CGColor;
    });
}
- (void)hide_ground {
    __weak WFPlace *me = self; uint64_t turn = ++self.grounds;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(FOLLOWED * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{ if (me.grounds == turn) me.box.layer.backgroundColor = NULL; });
}
- (void)see:(NSSize)size {}
- (void)end {}
- (void)when_ready:(void (^)(void))f { if (!self.dead) { f(); [self watch]; } }

- (bool)gives_back:(NSEvent *)e {
    uint32_t letter;
    if (e.keyCode == 53) { [self unfocus]; return true; }
    if (!wf_app_shortcut(e, &letter)) return false;
    NSEventModifierFlags f = e.modifierFlags;
    unsigned mods = 1 | (f & NSEventModifierFlagShift ? 2 : 0) | (f & NSEventModifierFlagOption ? 4 : 0) | (f & NSEventModifierFlagControl ? 8 : 0) | (e.isARepeat ? 16 : 0);
    wf_note(self, KEY, letter, e.keyCode, mods, 0, nil);
    return true;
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
    __weak WFPlace *me = self; uint64_t turn = ++self.turn;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(seconds * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{ if (me.turn == turn) [me ask]; });
}
- (void)ask {
    if (self.asking || self.dead || !self.started) return;
    self.asking = true; self.asked = CACurrentMediaTime();
    __weak WFPlace *me = self;
    wf_js(self.page, @"", nil, nil, wf_world(), ^(id r, NSError *e) {
        WFPlace *s = me; if (!s || s.dead) return;
        s.asking = false;
        if (!s.answered) s.answered = CACurrentMediaTime();
        if (s.hung) { s.hung = false; wf_note(s, AWAKE, 0, 0, 0, 0, nil); }
        double quiet = CACurrentMediaTime() - s.watched;
        s.still = quiet >= STILL_AFTER;
        [s ask_in:quiet < SOON ? SOON : s.still ? RARELY : LATER];
    });
    double at = self.asked;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(ANSWERS_WITHIN * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{
        WFPlace *s = me;
        if (s && !s.dead && !s.hung && s.asking && s.asked == at) [s hangs];
    });
}
- (void)hangs { self.hung = true; [self unfocus]; wf_note(self, STOPPED, HUNG, 0, 0, 0, nil); }
@end

NSString *wf_text(const uint8_t *s, size_t len) { return [[NSString alloc] initWithBytes:s length:len encoding:NSUTF8StringEncoding] ?: @""; }

void wf_add(WFPlace *s) { wf_join_pages(); if (!slots) slots = [NSMutableArray new]; [slots addObject:s]; }
void wf_remove(WFPlace *s) { s.gone = true; [s removeFromSuperview]; [slots removeObjectIdenticalTo:s]; }

WFPlace *wf_find(uint64_t window, uint32_t n) {
    for (WFPlace *s in slots) if (s.window_id == window && s.n == n) return s;
    return nil;
}
NSArray *wf_all(void) { return slots; }
NSArray *wf_slots(uint64_t window) {
    NSMutableArray<WFPlace *> *all = [NSMutableArray new];
    for (WFPlace *s in slots) if (s.window_id == window) [all addObject:s];
    return all;
}

bool wf_can_end(WKWebView *page) { return [page respondsToSelector:NSSelectorFromString(@"_webProcessIdentifier")]; }
static pid_t process_of(WKWebView *page) { return wf_can_end(page) ? [[page valueForKey:@"_webProcessIdentifier"] intValue] : 0; }

bool wf_share_process(WKWebView *a, WKWebView *b) { return a && b && (a == b || (process_of(a) && process_of(a) == process_of(b))); }
bool wf_kill(WKWebView *page) { pid_t p = process_of(page); return p > 1 && !kill(p, SIGKILL); }

// WebKit leaves an endless page running after its view is gone, with a processor busy.
void wf_end_process(WKWebView *page) {
    pid_t p = process_of(page);
    for (WFPlace *s in slots) if (s.page && s.page != page && process_of(s.page) == p) return;
    wf_kill(page);
}

// The public calls say yes to `forceUserGesture`. Not all systems have the second of these.
@interface WKWebView (Click)
- (void)_evaluateJavaScript:(NSString *)js asAsyncFunction:(BOOL)async withSourceURL:(NSURL *)from withArguments:(NSDictionary *)with forceUserGesture:(BOOL)click inFrame:(WKFrameInfo *)f inWorld:(WKContentWorld *)world completionHandler:(void (^)(id, NSError *))then;
- (void)_callAsyncJavaScript:(NSString *)js arguments:(NSDictionary *)with inFrame:(WKFrameInfo *)f inContentWorld:(WKContentWorld *)world withUserGesture:(BOOL)click completionHandler:(void (^)(id, NSError *))then;
@end
void wf_js(WKWebView *p, NSString *js, NSDictionary *with, WKFrameInfo *f, WKContentWorld *world, void (^then)(id, NSError *)) {
    if ([p respondsToSelector:@selector(_callAsyncJavaScript:arguments:inFrame:inContentWorld:withUserGesture:completionHandler:)]) [p _callAsyncJavaScript:js arguments:with inFrame:f inContentWorld:world withUserGesture:NO completionHandler:then];
    else if ([p respondsToSelector:@selector(_evaluateJavaScript:asAsyncFunction:withSourceURL:withArguments:forceUserGesture:inFrame:inWorld:completionHandler:)]) [p _evaluateJavaScript:js asAsyncFunction:YES withSourceURL:nil withArguments:with forceUserGesture:NO inFrame:f inWorld:world completionHandler:then];
    else [p callAsyncJavaScript:js arguments:with inFrame:f inContentWorld:world completionHandler:then];
}
void wf_ask(WKWebView *p, WKFrameInfo *f, NSString *js, NSDictionary *with, WKContentWorld *world, void (^then)(id)) { wf_js(p, js, with, f, world, ^(id r, NSError *e) { then(e ? nil : r); }); }

NSString *wf_problem(NSError *e) { return e.userInfo[@"WKJavaScriptExceptionMessage"] ?: e.localizedDescription; }

void webferatu_run(uint64_t window, uint32_t n, const uint8_t *script, size_t len, uint32_t ticket) { @autoreleasepool {
    WFPlace *s = wf_find(window, n); NSString *body = wf_text(script, len); __weak WFPlace *me = s;
    [s when_ready:^{
        wf_js(me.page, body, nil, nil, WKContentWorld.pageWorld, ^(id r, NSError *e) {
            if (!me || me.dead) return;
            id value = r ?: NSNull.null;
            NSData *json = !e && [NSJSONSerialization isValidJSONObject:@[value]] ? [NSJSONSerialization dataWithJSONObject:value options:NSJSONWritingFragmentsAllowed | NSJSONWritingWithoutEscapingSlashes error:nil] : nil;
            wf_note(me, ANSWER, ticket, json != nil, 0, 0, json ? [[NSString alloc] initWithData:json encoding:NSUTF8StringEncoding] : e ? wf_problem(e) : @"the answer is no JSON");
        });
    }];
} }

void webferatu_close(uint64_t window, uint32_t n) { @autoreleasepool {
    wf_forget(window, n);
    WFPlace *s = wf_find(window, n);
    if (!s) return;
    s.dead = true;
    [s unfocus];
    [s end];
    wf_remove(s);
} }

static NSRect rect(const Rect4 *r) { return NSMakeRect(r->x, r->y, r->w, r->h); }

static void place(WFPlace *s, const Rect4 *page, const Rect4 *shown, float radius, float zoom, float view) {
    if (!s.superview) return;
    [CATransaction setDisableActions:YES];
    [s stand:rect(page) shown:rect(shown)];
    [s see:NSMakeSize(page->w, view)];
    if (s.page.pageZoom != zoom) s.page.pageZoom = zoom;
    if (s.box.layer.cornerRadius != radius) s.box.layer.cornerRadius = radius;
}

void webferatu_place(uint64_t window, uint32_t n, const Rect4 *page, const Rect4 *shown, float radius, float zoom, float view) { @autoreleasepool {
    WFPlace *s = wf_find(window, n);
    if (!s.superview) return;
    Rect4 to = *page, part = *shown;
    bool moves = !NSEqualRects(s.asked_page, rect(page)) || !NSEqualRects(s.asked_part, rect(shown));
    s.asked_page = rect(page); s.asked_part = rect(shown);
    if (moves && wf_move_later(window, ^{ place(s, &to, &part, radius, zoom, view); })) return;
    place(s, page, shown, radius, zoom, view);
} }

void webferatu_hide(uint64_t window, uint32_t n) { @autoreleasepool { [wf_find(window, n) hide]; } }

void webferatu_enter(uint64_t window, uint32_t n, uint32_t back) { @autoreleasepool { [wf_find(window, n) enter:back]; } }

void webferatu_unfocus(uint64_t window) { @autoreleasepool { for (WFPlace *s in slots) if (s.window_id == window) [s unfocus]; } }
