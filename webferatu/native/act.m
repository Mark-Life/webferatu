// An agent uses a page. Its clicks and keys go straight into the web view, past the window: so the mouse and the keys of the person stay where they are.
// A second pointer shows where. As soon as the person uses the page, all of it ends.
#include "panel.h"
#include "act_js.h"

enum { CLICK = 0, TWICE, HOVER, TYPE, KEYS, CHOOSE, SCROLL, WAIT };
enum { DONE = 0, GONE, COVERED, OUTSIDE, NOT_READY, CANNOT, TIME_UP, REFUSED };
enum { FREE = 0, ASKED, OFF };
enum { HAS_TEXT = 0, HAS_ELEMENT, AT_ADDRESS, IS_QUIET };
// Seconds. A page that loads gets `LOADS`; the person has to be quiet for `PERSON`; the pointer goes `LEAVES` after the last act. Within `LIMIT` each act has its answer, whatever the page does.
static const double LOADS = 10, PERSON = 1, LEAVES = 3, AT_LEAST = 0.15, QUIET = 0.3, AT_MOST = 3, EVERY = 0.05, LOOKS = 0.25, LIMIT = 20;

static void in_s(double t, void (^f)(void)) { dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(t * NSEC_PER_SEC)), dispatch_get_main_queue(), f); }

static NSString *const KEEPS = @"_setShouldSuppressFirstResponderChanges:";
bool wf_keeps_keys(WKWebView *p, BOOL on) {
    SEL set = NSSelectorFromString(KEEPS);
    if (![p respondsToSelector:set]) return false;
    ((void (*)(id, SEL, BOOL))[p methodForSelector:set])(p, set, on);
    return true;
}

// `super` is WebKit: an event that comes by this road is not one of the person.
@interface WFBrowser (Agent)
- (void)agent:(NSEvent *)e;
@end
@implementation WFBrowser (Agent)
- (void)agent:(NSEvent *)e {
    switch (e.type) {
        case NSEventTypeLeftMouseDown: [super mouseDown:e]; break;
        case NSEventTypeLeftMouseUp: [super mouseUp:e]; break;
        case NSEventTypeMouseMoved: {
            // A newer WebKit hears this only as the owner of its tracking area.
            bool told = false;
            for (NSTrackingArea *t in self.trackingAreas) if (t.owner != self && [t.owner respondsToSelector:@selector(mouseMoved:)]) { [t.owner mouseMoved:e]; told = true; }
            if (!told) [super mouseMoved:e];
            break;
        }
        case NSEventTypeKeyDown: [super keyDown:e]; break;
        case NSEventTypeKeyUp: [super keyUp:e]; break;
        default: break;
    }
}
@end

@interface WFAct : NSObject
@property (nonatomic) uint32_t ticket;
@property (nonatomic) int kind;
@property (nonatomic) NSPoint at;
@property (nonatomic) double a, b, began;
// `must`: what the element said to the person, or to the agent at a place. `where`: the address that the person saw.
@property (nonatomic) NSString *on, *text, *before, *address, *where;
@property (nonatomic) WKFrameInfo *frame;
@property (nonatomic) NSArray *around, *must;
@property (nonatomic) NSArray<NSWindow *> *windows;
@property (nonatomic) uint64_t page;
// The last look that the agent had when it asked.
@property (nonatomic) uint32_t read, first;
// `fixed`: for a place. `asks`: the person must say yes. `shut`: it opened a menu or a window. `pressed`: the page has it, so it is done. `anew`: the person was asked twice, as a number had changed.
@property (nonatomic) bool over, fixed, asks, asked, allowed, anew, colors, shut, pressed;
@end
@implementation WFAct @end

// One act after the other.
@interface WFHands : NSObject
@property (nonatomic, weak) WFPanel *panel;
@property (nonatomic) NSMutableArray<WFAct *> *all;
@property (nonatomic) WFGhost *ghost;
@property (nonatomic) uint64_t acts;
// The looks there were at the last press.
@property (nonatomic) uint32_t changed;
// The frames with a guard in them.
@property (nonatomic) NSMutableArray *guarded;
// `on`: the agent has the page, so a click of the person takes it. `taken`: that has happened.
@property (nonatomic) bool on, taken;
@end

static NSEvent *mouse(NSEventType t, WKWebView *p, NSPoint at, int clicks) {
    return [NSEvent mouseEventWithType:t location:[p convertPoint:at toView:nil] modifierFlags:0 timestamp:NSProcessInfo.processInfo.systemUptime windowNumber:p.window.windowNumber context:nil eventNumber:0 clickCount:clicks pressure:t == NSEventTypeLeftMouseDown];
}
static NSDictionary<NSString *, NSArray *> *keys(void) {
    #define ARROW(c) ([NSString stringWithFormat:@"%C", (unichar)(c)])
    return @{ @"Enter": @[@"\r", @36], @"Tab": @[@"\t", @48], @"Escape": @[@"\x1b", @53], @"Backspace": @[@"\x7f", @51], @"Space": @[@" ", @49], @"Delete": @[ARROW(NSDeleteFunctionKey), @117],
        @"ArrowUp": @[ARROW(NSUpArrowFunctionKey), @126], @"ArrowDown": @[ARROW(NSDownArrowFunctionKey), @125], @"ArrowLeft": @[ARROW(NSLeftArrowFunctionKey), @123], @"ArrowRight": @[ARROW(NSRightArrowFunctionKey), @124],
        @"Home": @[ARROW(NSHomeFunctionKey), @115], @"End": @[ARROW(NSEndFunctionKey), @119], @"PageUp": @[ARROW(NSPageUpFunctionKey), @116], @"PageDown": @[ARROW(NSPageDownFunctionKey), @121] };
}

@implementation WFHands
- (bool)lives:(WFAct *)a { return !a.over && self.panel && !self.panel.dead && self.all.firstObject == a; }
- (void)add:(WFAct *)a {
    if (self.taken) return;
    self.on = true; self.acts++; [self.all addObject:a];
    if (a.fixed) [self pin:a];
    if (self.all.count == 1) [self begin];
}
- (void)begin {
    WFAct *a = self.all.firstObject;
    if (!a) { [self rest]; return; }
    a.began = CACurrentMediaTime();
    [self limit:a];
    [self start:a];
}
- (void)limit:(WFAct *)a {
    if (![self lives:a]) return;
    double left = a.asked && !a.allowed ? 1 : a.began + LIMIT + (a.kind == WAIT ? fmin(fmax(a.a, 0), 1e6) : 0) - CACurrentMediaTime();
    if (left > 0) in_s(left, ^{ [self limit:a]; });
    else if (a.pressed) [self end:a how:DONE say:@""];
    else [self end:a how:NOT_READY say:@"the page does not answer"];
}
// The pointer stays for a moment.
- (void)rest {
    uint64_t acts = self.acts;
    in_s(LEAVES, ^{ if (self.acts == acts && !self.all.count) [self leave]; });
}
- (void)leave {
    [self.ghost removeFromSuperview]; self.ghost = nil;
    for (id f in self.guarded) [self guard:f for:@"" on:false then:^{}];
    [self.guarded removeAllObjects];
}
- (bool)works { return self.all.count || self.guarded.count; }
- (void)stop { for (WFAct *a in self.all) a.over = true; [self.all removeAllObjects]; [self leave]; }
- (void)refuse {
    if (!self.all.count) return;
    for (WFAct *a in self.all) wf_note(self.panel, DID, a.ticket, a.pressed ? DONE : REFUSED, 0, 0, nil);
    [self stop];
}
- (void)allow:(uint32_t)ticket yes:(bool)yes {
    WFAct *a = self.all.firstObject;
    if (a.ticket != ticket || !a.asked || a.allowed) return;
    if (!yes) { [self end:a how:REFUSED say:@""]; return; }
    a.allowed = true; a.began = CACurrentMediaTime();
    if ([a.where isEqual:self.panel.page.URL.absoluteString ?: @""]) [self start:a]; else [self end:a how:GONE say:@"the page has another address now"];
}
// True: the person has to say yes first. Then all of it is looked at again.
- (bool)asks:(WFAct *)a for:(NSDictionary *)r {
    if (!a.asks || a.allowed) return false;
    NSURL *u = self.panel.page.URL; WKSecurityOrigin *f = a.frame.securityOrigin;
    NSString *(^site)(NSString *, NSString *, NSInteger) = ^(NSString *how, NSString *host, NSInteger port) { return host.length ? [NSString stringWithFormat:port ? @"%@://%@:%ld" : @"%@://%@", how, host, (long)port] : @""; };
    a.asked = true; a.must = r[@"must"]; a.where = u.absoluteString ?: @"";
    wf_note(self.panel, WANTS, a.ticket, [r[@"secret"] boolValue], 0, 0, [@[r[@"as"] ?: @"", site(u.scheme, u.host, u.port.integerValue), a.frame ? site(f.protocol, f.host, f.port) : @""] componentsJoinedByString:@"\x1f"]);
    return true;
}
// Only a number is another one since the person said yes: it is shown once more.
- (void)numbers:(NSDictionary *)r of:(WFAct *)a {
    if (![r[@"digits"] boolValue] || !a.allowed || a.anew) return;
    a.anew = true; a.asked = a.allowed = false; a.must = nil;
}
- (void)press_begins:(WFAct *)a { a.pressed = true; self.changed = self.panel.looks; wf_note(self.panel, PRESSED, a.ticket, 0, 0, 0, nil); }

- (void)start:(WFAct *)a {
    WFPanel *s = self.panel; double now = CACurrentMediaTime();
    if (![self lives:a]) return;
    void (^later)(void) = ^{ in_s(EVERY, ^{ [self start:a]; }); };
    if (now - s.person < PERSON) { later(); return; }
    bool waits = a.kind == WAIT;
    if (s.stands_still) { [self end:a how:NOT_READY say:@"the page waits for an answer to its question"]; return; }
    if (!waits && (s.trouble || s.hidden || s.page.hidden || s.hung)) { [self end:a how:NOT_READY say:s.hidden ? @"the panel is not shown" : @"there is no page"]; return; }
    if (!waits && (s.loads_now || !s.page.backForwardList.currentItem)) { if (now - a.began > LOADS) [self end:a how:NOT_READY say:@"the page still loads"]; else later(); return; }
    if (!waits && ![s.page respondsToSelector:NSSelectorFromString(KEEPS)]) { [self end:a how:CANNOT say:@"this macOS would take the keys from the person"]; return; }
    if (!waits && (a.fixed || !a.on.length) && a.read < s.first) { [self end:a how:GONE say:@"you have not seen this page yet: look first"]; return; }
    wf_words(s, false, ^(NSString *words, uint32_t look) {
        if (![self lives:a]) return;
        a.before = words; a.address = s.page.URL.absoluteString; a.page = s.page.backForwardList.currentItem.hash; a.first = s.first; a.windows = s.window.childWindows; a.colors = NSColorPanel.sharedColorPanelExists && NSColorPanel.sharedColorPanel.visible;
        if (waits) [self look:a];
        else if (a.kind == KEYS) [self press:a];
        else if (a.fixed) [self use:a];
        else if (a.on.length) [self find:a];
        else if (![self asks:a for:@{}]) [self scroll:a];
    });
}

// Which frame has the element with this name, and the way to it.
- (void)find:(WFAct *)a {
    [self frames:^(NSMutableArray *all) { [self try:a frames:all gone:false]; }];
}
// Each with the way to it: the frame around it, its number there, and how many there are.
- (void)frames:(void (^)(NSMutableArray *))then {
    wf_frames(self.panel.page, ^(id tree) {
        NSMutableArray *all = [NSMutableArray arrayWithObject:@[NSNull.null, @[]]];
        void (^__block add)(id, NSArray *);
        void (^walk)(id, NSArray *) = ^(id node, NSArray *way) {
            NSArray *in = [node respondsToSelector:@selector(childFrames)] ? [node valueForKey:@"childFrames"] : nil;
            for (NSUInteger k = 0; k < in.count && all.count < 60; k++) {
                WKFrameInfo *f = wf_info(in[k]);
                if (!f) continue;
                NSArray *inner = [@[@[way.count ? way[0][3] : NSNull.null, @(k), @(in.count), f]] arrayByAddingObjectsFromArray:way];
                [all addObject:@[f, inner]];
                add(in[k], inner);
            }
        };
        add = walk;
        if (tree) walk(tree, @[]);
        add = nil;
        then(all);
    });
}
- (void)try:(WFAct *)a frames:(NSMutableArray *)all gone:(bool)gone {
    if (![self lives:a]) return;
    NSArray *f = all.firstObject;
    if (!f) { [self end:a how:GONE say:gone ? @"" : @"no page here ever had this name: look again"]; return; }
    [all removeObjectAtIndex:0];
    WKFrameInfo *info = f[0] == NSNull.null ? nil : f[0];
    wf_ask(self.panel.page, info, HAS_JS, @{ @"id": a.on, @"from": @0 }, wf_world(), ^(NSDictionary *r) {
        if (!r || r[@"why"]) { [self try:a frames:all gone:gone || [r[@"why"] intValue] == GONE]; return; }
        a.frame = info; a.around = f[1];
        [self use:a];
    });
}
// What stands at the place. `then` gets nothing when it is something else than before.
- (void)same:(WFAct *)a then:(void (^)(bool))then {
    double zoom = self.panel.page.pageZoom;
    wf_at(self.panel, NSMakePoint(a.at.x / zoom, a.at.y / zoom), true, ^(NSDictionary *found, WKFrameInfo *f) {
        if (!found || a.over) { then(false); return; }
        if (!a.on.length) { a.on = found[@"name"]; a.frame = f; }
        if ([a.on isEqual:found[@"name"]]) { then(true); return; }
        wf_ask(self.panel.page, f, HOLDS_JS, @{ @"id": a.on, @"other": found[@"name"], @"from": @0, @"top": @(f == nil) }, wf_world(), ^(id r) { then([r isKindOfClass:NSNumber.class] && [r boolValue]); });
    });
}
// An act for a place means what stands there when it is asked for, not what the acts before it bring there.
- (void)pin:(WFAct *)a {
    WFPanel *s = self.panel;
    if (a.read < s.first || s.loads_now || s.page.hidden || s.hidden || s.stands_still || !NSPointInRect(a.at, s.page.bounds)) return;
    [self same:a then:^(bool yes) { if (yes) [self ask_plan:a then:^(NSDictionary *r) { if (!a.must) a.must = r[@"must"]; }]; }];
}
- (void)ask_plan:(WFAct *)a then:(void (^)(NSDictionary *))then {
    NSString *kind = @[@"click", @"click", @"hover", @"type", @"", @"choose", @"scroll"][a.kind];
    uint32_t look = self.panel.looks + 1;
    wf_ask(self.panel.page, a.frame, PLAN_JS, @{ @"id": a.on, @"from": @0, @"kind": kind, @"fixed": @(a.fixed), @"read": a.fixed ? @(-1) : @(a.read), @"look": @(look), @"must": a.must ?: NSNull.null, @"loose": @(a.read > self.changed), @"top": @(a.frame == nil) }, wf_world(), ^(NSDictionary *r) {
        // What `Gone` says counts as read.
        if ([r[@"told"] boolValue]) self.panel.looks = MAX(self.panel.looks, look);
        [self numbers:r of:a];
        then(r);
    });
}
- (void)use:(WFAct *)a {
    if (a.kind == SCROLL) { [self plan:a then:^(NSDictionary *r, NSPoint at, NSRect box) { if (![self asks:a for:r]) [self scroll:a]; }]; return; }
    [self plan:a then:^(NSDictionary *r, NSPoint at, NSRect box) {
        [self show:at around:box];
        in_s(WF_MOVES + 0.05, ^{ [self guard:a for:a.on around:a.around then:^{
            // It may have moved meanwhile.
            [self plan:a then:^(NSDictionary *r, NSPoint at, NSRect box) {
                [self show:at around:box];
                if (![self asks:a for:r]) [self act:a at:at];
            }];
        }]; });
    }];
}
// Where it is, if it still is what the agent and the person meant.
- (void)plan:(WFAct *)a then:(void (^)(NSDictionary *, NSPoint, NSRect))then {
    if (![self lives:a]) return;
    if (!a.fixed) { [self place:a then:then]; return; }
    if (!NSPointInRect(a.at, self.panel.page.bounds)) { [self end:a how:OUTSIDE say:@"this is not in the panel"]; return; }
    [self same:a then:^(bool yes) {
        if (![self lives:a]) return;
        if (yes) [self place:a then:then]; else [self end:a how:GONE say:a.on.length ? @"something else stands there now" : @"nothing stands there"];
    }];
}
- (void)place:(WFAct *)a then:(void (^)(NSDictionary *, NSPoint, NSRect))then {
    [self ask_plan:a then:^(NSDictionary *r) {
        if (![self lives:a]) return;
        if (!r || r[@"why"]) { [self end:a how:r ? [r[@"why"] intValue] ?: GONE : NOT_READY say:r[@"say"]]; return; }
        if (a.fixed) { if (!a.must) a.must = r[@"must"]; then(r, a.at, NSMakeRect(a.at.x - 8, a.at.y - 8, 16, 16)); return; }
        if (a.kind == SCROLL) { then(r, NSZeroPoint, NSZeroRect); return; }
        NSArray *b = r[@"box"]; NSPoint at = NSMakePoint([r[@"x"] doubleValue], [r[@"y"] doubleValue]);
        [self out:a from:0 at:at box:NSMakeRect([b[0] doubleValue], [b[1] doubleValue], [b[2] doubleValue], [b[3] doubleValue]) then:^(NSPoint at, NSRect box) {
            double zoom = self.panel.page.pageZoom;
            at = NSMakePoint(at.x * zoom, at.y * zoom);
            if (!NSPointInRect(at, self.panel.page.bounds)) { [self end:a how:OUTSIDE say:@"it is out of sight"]; return; }
            then(r, at, NSMakeRect(at.x + box.origin.x * zoom, at.y + box.origin.y * zoom, box.size.width * zoom, box.size.height * zoom));
        }];
    }];
}
- (void)out:(WFAct *)a from:(NSUInteger)i at:(NSPoint)at box:(NSRect)b then:(void (^)(NSPoint, NSRect))then {
    if (i >= a.around.count) { then(at, b); return; }
    NSArray *w = a.around[i]; WKFrameInfo *f = w[0] == NSNull.null ? nil : w[0];
    wf_ask(self.panel.page, f, AROUND_JS, @{ @"from": @0, @"k": w[1], @"count": w[2], @"x": @(at.x), @"y": @(at.y), @"top": @(f == nil) }, wf_world(), ^(NSDictionary *r) {
        if (![self lives:a]) return;
        if (!r || r[@"why"]) { [self end:a how:r ? [r[@"why"] intValue] : NOT_READY say:r[@"say"]]; return; }
        double x = [r[@"w"] doubleValue], y = [r[@"h"] doubleValue];
        [self out:a from:i + 1 at:NSMakePoint([r[@"x"] doubleValue], [r[@"y"] doubleValue]) box:NSMakeRect(b.origin.x * x, b.origin.y * y, b.size.width * x, b.size.height * y) then:then];
    });
}
- (void)guard:(id)frame for:(NSString *)name on:(bool)on then:(void (^)(void))then {
    WKWebView *p = self.panel.page; WKFrameInfo *f = frame == NSNull.null ? nil : frame;
    if (!p) { then(); return; }
    wf_ask(p, f, PICKERS_JS, @{ @"on": @(on) }, WKContentWorld.pageWorld, ^(id r) {});
    wf_ask(p, f, GUARD_JS, @{ @"on": @(on), @"id": name, @"from": @0, @"top": @(f == nil) }, wf_world(), ^(id r) { then(); });
}
// In the frame of the act and in those around it.
- (void)guard:(WFAct *)a for:(NSString *)name around:(NSArray *)around then:(void (^)(void))then {
    if (![self lives:a]) return;
    NSMutableArray *all = [NSMutableArray arrayWithObject:a.frame ?: NSNull.null];
    for (NSArray *w in around) [all addObject:w[0]];
    if (a.frame && !around.count) [all addObject:NSNull.null];
    __block NSUInteger left = all.count;
    for (NSUInteger i = 0; i < all.count; i++) {
        if (![self.guarded containsObject:all[i]]) [self.guarded addObject:all[i]];
        [self guard:all[i] for:i ? @"" : name on:true then:^{ if (!--left && [self lives:a]) then(); }];
    }
}
- (void)show:(NSPoint)at around:(NSRect)r {
    WFPanel *s = self.panel;
    if (!self.ghost) { self.ghost = [[WFGhost alloc] initWithFrame:s.box.bounds]; [s.box addSubview:self.ghost positioned:NSWindowAbove relativeTo:s.page]; }
    [self.ghost go:at around:r];
}
// For the page it is a click: it may open one window.
- (void)counts { self.panel.spent = false; self.panel.touched = CACurrentMediaTime(); self.panel.answered = 0; [self.panel watch]; }
- (void)act:(WFAct *)a at:(NSPoint)at {
    WFBrowser *p = (WFBrowser *)self.panel.page;
    if (a.kind == HOVER) [self press_begins:a];
    [p agent:mouse(NSEventTypeMouseMoved, p, at, 0)];
    // WebKit does not tell of each move. The next question comes after it in any case.
    [self handled:a within:AT_LEAST then:^{
        if (a.kind == HOVER || a.kind == CHOOSE) { [self go_on:a]; return; }
        // The mouse may have brought something up there.
        [self plan:a then:^(NSDictionary *r, NSPoint at, NSRect box) {
            if ([self asks:a for:r]) return;
            if ([r[@"own"] boolValue]) [self go_on:a]; else [self click:a at:at];
        }];
    }];
}
- (void)click:(WFAct *)a at:(NSPoint)at {
    WFBrowser *p = (WFBrowser *)self.panel.page;
    [self counts];
    if (a.kind != TYPE) [self press_begins:a];
    for (int n = 1; n <= (a.kind == TWICE ? 2 : 1); n++) { [p agent:mouse(NSEventTypeLeftMouseDown, p, at, n)]; [p agent:mouse(NSEventTypeLeftMouseUp, p, at, n)]; }
    [self handled:a within:AT_MOST then:^{ [self go_on:a]; }];
}
// The page answers a mouse when it can. One that asks the person something does not answer until then.
- (void)handled:(WFAct *)a within:(double)most then:(void (^)(void))then {
    SEL after = NSSelectorFromString(@"_doAfterProcessingAllPendingMouseEvents:"); WKWebView *p = self.panel.page; double since = CACurrentMediaTime();
    __block bool heard = ![p respondsToSelector:after];
    if (!heard) ((void (*)(id, SEL, void (^)(void)))[p methodForSelector:after])(p, after, ^{ heard = true; });
    [self until:^bool { return heard || self.panel.stands_still || CACurrentMediaTime() - since > most; } of:a then:then];
}
- (void)until:(bool (^)(void))right of:(WFAct *)a then:(void (^)(void))then {
    if (![self lives:a]) return;
    if (right()) then(); else in_s(0.02, ^{ [self until:right of:a then:then]; });
}
- (void)go_on:(WFAct *)a {
    if (a.kind == TYPE) [self script:a js:TYPE_JS with:@{ @"id": a.on, @"text": a.text, @"add": @(a.a != 0) }];
    else if (a.kind == CHOOSE) [self script:a js:CHOOSE_JS with:@{ @"id": a.on, @"text": a.text }];
    else if (a.kind == HOVER) [self script:a js:HOVER_JS with:@{ @"id": a.on }];
    else [self settle:a];
}
- (void)scroll:(WFAct *)a { [self script:a js:SCROLL_JS with:@{ @"id": a.on, @"right": @(a.a), @"down": @(a.b) }]; }
// A key goes to what has the focus, so that must be no field that opens a menu with it.
- (void)press:(WFAct *)a {
    NSArray *k = keys()[a.text];
    if (!k) { [self end:a how:CANNOT say:[@"keys: " stringByAppendingString:[[keys().allKeys sortedArrayUsingSelector:@selector(compare:)] componentsJoinedByString:@", "]]]; return; }
    [self frames:^(NSMutableArray *all) { [self focus:a in:all[0] of:all again:a.asked then:^(NSDictionary *r, NSArray *f) {
        if ([self asks:a for:r]) return;
        [self guard:a for:@"" around:f[1] then:^{ [self focus:a in:f of:all again:true then:^(NSDictionary *r, NSArray *f) { if (![self asks:a for:r]) [self press:a key:k]; }]; }];
    }]; }];
}
- (void)focus:(WFAct *)a in:(NSArray *)f of:(NSArray *)all again:(bool)again then:(void (^)(NSDictionary *, NSArray *))then {
    if (![self lives:a]) return;
    a.frame = f[0] == NSNull.null ? nil : f[0];
    wf_ask(self.panel.page, a.frame, FOCUS_JS, @{ @"from": @0, @"key": [a.text isEqual:@"Space"] ? @" " : a.text, @"again": @(again), @"must": a.must ?: NSNull.null }, wf_world(), ^(NSDictionary *r) {
        if (![self lives:a]) return;
        if (!r || r[@"why"]) { [self end:a how:r ? [r[@"why"] intValue] : NOT_READY say:r ? r[@"say"] : @"the page does not answer"]; return; }
        if (!r[@"inner"]) { [self numbers:r of:a]; then(r, f); return; }
        for (NSArray *g in all) {
            NSArray *way = [g[1] firstObject];
            if (way && way[0] == f[0] && [way[1] isEqual:r[@"inner"]] && [way[2] isEqual:r[@"count"]]) { [self focus:a in:g of:all again:again then:then]; return; }
        }
        [self end:a how:CANNOT say:@"the frame that has the focus cannot be found"];
    });
}
- (void)press:(WFAct *)a key:(NSArray *)k {
    WFBrowser *p = (WFBrowser *)self.panel.page;
    [self counts]; [self press_begins:a];
    // WebKit sends a key that the page does not use to the app again. Without a window it does not reach the field of the person.
    for (NSNumber *t in @[@(NSEventTypeKeyDown), @(NSEventTypeKeyUp)])
        [p agent:[NSEvent keyEventWithType:t.unsignedIntegerValue location:NSZeroPoint modifierFlags:0 timestamp:NSProcessInfo.processInfo.systemUptime windowNumber:0 context:nil characters:k[0] charactersIgnoringModifiers:k[0] isARepeat:NO keyCode:[k[1] unsignedShortValue]]];
    [self settle:a];
}
- (void)script:(WFAct *)a js:(NSString *)js with:(NSDictionary *)with {
    NSMutableDictionary *all = [with mutableCopy]; all[@"from"] = @0;
    __block bool heard = false;
    void (^done)(NSDictionary *) = ^(NSDictionary *r) {
        if (heard || ![self lives:a]) return;
        heard = true;
        if (r[@"why"]) [self end:a how:[r[@"why"] intValue] ?: GONE say:r[@"say"]]; else [self settle:a];
    };
    if (!a.pressed) [self press_begins:a];
    // It may ask the person something, and wait for that.
    in_s(AT_MOST, ^{ done(nil); });
    wf_ask(self.panel.page, a.frame, js, all, wf_world(), done);
}

- (bool)quiet:(double)since {
    WFPanel *s = self.panel; double now = CACurrentMediaTime(); bool open = s.loads_now || s.goes_soon;
    for (NSNumber *t in s.loads.allValues) open |= now - t.doubleValue < AT_MOST;
    return !open && now - since > AT_LEAST && now - s.asked_web > QUIET;
}
// What came of it. The page gets a moment to change.
- (void)settle:(WFAct *)a { [self settle:a since:CACurrentMediaTime()]; }
- (void)settle:(WFAct *)a since:(double)since {
    if (![self lives:a]) return;
    WFPanel *s = self.panel;
    if (s.stands_still || s.page.hidden) { [self end:a how:DONE say:@"" after:a.before]; return; }
    if (![self quiet:since] && CACurrentMediaTime() - since < AT_MOST) { in_s(EVERY, ^{ [self settle:a since:since]; }); return; }
    [self closes:a];
    // WebKit never answers for a frame of the page before.
    void (^ask)(void (^)(NSDictionary *)) = ^(void (^then)(NSDictionary *)) { if (s.first != a.first) then(nil); else wf_ask(s.page, a.frame, CAME_JS, @{}, wf_world(), then); };
    ask(^(NSDictionary *r) {
        if (![self lives:a]) return;
        if (a.shut || [r[@"shut"] boolValue]) { [self end:a how:CANNOT say:@"it opens a menu or a window of macOS: that was stopped"]; return; }
        if ([r[@"hit"] length] && (a.kind == CLICK || a.kind == TWICE)) { [self end:a how:COVERED say:r[@"hit"]]; return; }
        if (s.stands_still) { [self end:a how:DONE say:@"" after:a.before]; return; }
        wf_words(s, true, ^(NSString *words, uint32_t look) {
            if (![self lives:a]) return;
            // Another page was on its way while this one was read.
            if ((s.goes_soon || s.loads_now) && CACurrentMediaTime() - since < AT_MOST) { [self settle:a since:since]; return; }
            [self end:a how:DONE say:@"" after:s.stands_still ? a.before : words look:look];
        });
    });
}
// A window of WebKit that hangs on ours, or the one for colors, is there since this act.
- (void)closes:(WFAct *)a {
    for (NSWindow *w in self.panel.window.childWindows.copy)
        if (![a.windows containsObject:w] && ([w.className hasPrefix:@"WK"] || [w.className hasPrefix:@"_NSPopover"])) { [w orderOut:nil]; a.shut = true; }
    if (!NSColorPanel.sharedColorPanelExists || !NSColorPanel.sharedColorPanel.visible || a.colors) return;
    [NSColorPanel.sharedColorPanel orderOut:nil]; a.shut = true;
}
- (void)look:(WFAct *)a {
    if (![self lives:a]) return;
    WFPanel *s = self.panel; int until = (int)a.at.x;
    void (^found)(bool) = ^(bool yes) {
        if (![self lives:a]) return;
        if (yes) [self settle:a since:0];
        else if (CACurrentMediaTime() - a.began > a.a) [self end:a how:TIME_UP say:@""];
        else in_s(LOOKS, ^{ [self look:a]; });
    };
    if (until == IS_QUIET) found([self quiet:a.began]);
    else if (until == AT_ADDRESS) found(!s.loads_now && !s.trouble && [s.page.URL.absoluteString containsString:a.text]);
    else if (s.stands_still) found(false);
    else if (until == HAS_TEXT) wf_words(s, false, ^(NSString *words, uint32_t look) { found([words containsString:a.text]); });
    else wf_ask(s.page, nil, THERE_JS, @{ @"from": @0, @"text": a.text }, wf_world(), ^(NSDictionary *r) { if (r[@"why"] && [self lives:a]) [self end:a how:CANNOT say:r[@"say"]]; else found([r[@"there"] boolValue]); });
}
- (void)end:(WFAct *)a how:(int)how say:(NSString *)say { [self end:a how:how say:say after:nil]; }
- (void)end:(WFAct *)a how:(int)how say:(NSString *)say after:(NSString *)after { [self end:a how:how say:say after:after look:how == GONE ? self.panel.looks : 0]; }
- (void)end:(WFAct *)a how:(int)how say:(NSString *)say after:(NSString *)after look:(uint32_t)look {
    if (![self lives:a]) return;
    WFPanel *s = self.panel; WKWebView *p = s.page;
    a.over = true;
    [self.all removeObjectAtIndex:0];
    bool other = a.address && (![a.address isEqual:p.URL.absoluteString ?: @""] || a.page != p.backForwardList.currentItem.hash);
    wf_note(s, DID, a.ticket, how, (other ? 1 : 0) | (s.questions.count ? 2 : 0) | (uint64_t)look << 2, 0, [@[say ?: @"", after ? a.before ?: @"" : @"", after ?: @""] componentsJoinedByString:@"\x1e"]);
    [self begin];
}
@end

@implementation WFPanel (Acts)
- (void)used_by_person {
    self.person = CACurrentMediaTime();
    if (!self.hands.on) { [self.hands leave]; return; }
    [self.hands stop];
    self.hands.on = false; self.hands.taken = true;
    wf_note(self, TAKEN, 0, 0, 0, 0, nil);
}
- (void)ends_acting { [self.hands stop]; }
- (bool)agent_works { return self.hands.works; }
- (void)agent_opened { self.hands.all.firstObject.shut = true; }
@end

static WFHands *hands_of(uint64_t window, uint32_t n) {
    WFPlace *s = wf_find(window, n);
    if (![s isKindOfClass:WFPanel.class]) return nil;
    WFPanel *p = (WFPanel *)s;
    if (!p.hands) {
        p.hands = [WFHands new]; p.hands.panel = p; p.hands.all = [NSMutableArray new]; p.hands.guarded = [NSMutableArray new];
        wf_watch_menus(p);
    }
    return p.hands;
}

void webferatu_act(uint64_t window, uint32_t n, uint32_t ticket, uint32_t read, uint32_t asks, uint32_t kind, float x, float y, float a, float b, const uint8_t *text, size_t len) { @autoreleasepool {
    WFAct *act = [WFAct new];
    NSArray<NSString *> *t = [wf_text(text, len) componentsSeparatedByString:@"\x1f"];
    act.ticket = ticket; act.read = read; act.asks = asks && kind != WAIT; act.kind = (int)kind; act.at = NSMakePoint(x, y); act.a = a; act.b = b; act.on = t[0]; act.text = t.count > 1 ? t[1] : @"";
    act.fixed = !act.on.length && x >= 0 && kind != WAIT && kind != KEYS;
    [hands_of(window, n) add:act];
} }
void webferatu_allow(uint64_t window, uint32_t n, uint32_t ticket, uint32_t yes) { @autoreleasepool { [hands_of(window, n) allow:ticket yes:yes]; } }
void webferatu_hands(uint64_t window, uint32_t n, uint32_t how) { @autoreleasepool {
    WFHands *h = hands_of(window, n);
    if (how == OFF) [h refuse];
    if (how != OFF) for (WFAct *a in h.all) a.asks = how == ASKED && a.kind != WAIT;
    h.on = how != OFF; h.taken = false;
    if (how == FREE && h.all.count) [h allow:h.all.firstObject.ticket yes:true];
} }
