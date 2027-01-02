// An agent uses a page. Its clicks and keys go straight into the web view, past the window: so the mouse and the keys of the person stay where they are.
// A second pointer shows where. As soon as the person uses the page, all of it ends.
#include "hands.h"

static NSString *const KEEPS = @"_setShouldSuppressFirstResponderChanges:";
bool wf_keeps_keys(WKWebView *p, BOOL on) {
    SEL set = NSSelectorFromString(KEEPS);
    if (![p respondsToSelector:set]) return false;
    ((void (*)(id, SEL, BOOL))[p methodForSelector:set])(p, set, on);
    return true;
}

void wf_deaf(WKWebView *p, BOOL on) {
    SEL set = NSSelectorFromString(@"_setIgnoresNonWheelEvents:");
    if ([p respondsToSelector:set]) ((void (*)(id, SEL, BOOL))[p methodForSelector:set])(p, set, on);
}

@implementation WFBrowser (Agent)
- (void)agent:(NSEvent *)e {
    bool lift = self.dragged && !self.picked;
    if (lift) wf_deaf(self, NO);
    switch (e.type) {
        case NSEventTypeLeftMouseDown: [super mouseDown:e]; break;
        case NSEventTypeLeftMouseUp: [super mouseUp:e]; break;
        case NSEventTypeLeftMouseDragged: [super mouseDragged:e]; break;
        case NSEventTypeRightMouseDown: [super rightMouseDown:e]; break;
        case NSEventTypeRightMouseUp: [super rightMouseUp:e]; break;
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
    if (lift) wf_deaf(self, YES);
    if (e.type != NSEventTypeKeyDown && e.type != NSEventTypeKeyUp) [self owes:e.type == NSEventTypeRightMouseDown];
}
// The menu of a right click comes some time after WebKit has handled it.
- (void)owes:(bool)right {
    static uint64_t count; uint64_t mine = self.owed = ++count; SEL after = NSSelectorFromString(@"_doAfterProcessingAllPendingMouseEvents:"); __weak WFBrowser *me = self;
    self.right |= right;
    void (^done)(void) = ^{ if (me.owed != mine) return; me.owed = 0; me.right = false; [me.panel agent_handled]; };
    void (^handled)(void) = ^{ if (me.right) in_s(MENU, done); else done(); };
    if ([self respondsToSelector:after]) ((void (*)(id, SEL, void (^)(void)))[self methodForSelector:after])(self, after, handled); else in_s(AT_MOST, done);
}
@end

@implementation WFAct @end

NSEvent *wf_mouse(NSEventType t, WKWebView *p, NSPoint at, int clicks) {
    return [NSEvent mouseEventWithType:t location:[p convertPoint:at toView:nil] modifierFlags:0 timestamp:NSProcessInfo.processInfo.systemUptime windowNumber:p.window.windowNumber context:nil eventNumber:0 clickCount:clicks pressure:t == NSEventTypeLeftMouseDown || t == NSEventTypeLeftMouseDragged];
}

@implementation WFHands
- (bool)lives:(WFAct *)a { a = a.of ?: a; return !a.over && self.panel && !self.panel.dead && self.all.firstObject == a; }
- (void)add:(WFAct *)a {
    if (self.taken) return;
    self.on = true; self.leaves = false; self.acts++; [self.all addObject:a];
    if (a.fixed) [self pin:a];
    if (a.to.fixed) [self pin:a.to];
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
    self.leaves = true;
    [self unguard];
}
// One rule for all that an act could still bring: its guards stay until WebKit has handled its last event, or the page is gone.
- (void)unguard {
    if (!self.leaves || ((WFBrowser *)self.panel.page).owed) return;
    self.leaves = false;
    for (id f in self.guarded) [self guard:f for:@"" on:false then:^{}];
    [self.guarded removeAllObjects];
}
- (bool)works { return self.all.count || self.guarded.count; }
- (void)stop { for (WFAct *a in self.all) { a.over = true; [self let_go:a]; } [self.all removeAllObjects]; [self leave]; }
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
    a = a.of ?: a;
    if (![r[@"digits"] boolValue] || !a.allowed || a.anew) return;
    a.anew = true; a.asked = a.allowed = false; a.must = a.to.must = nil;
}
- (void)press_begins:(WFAct *)a { a.pressed = true; if (a.kind == CLICK || a.kind == TWICE || a.kind == TYPE) self.panel.strayed = false; self.changed = self.panel.looks; wf_note(self.panel, PRESSED, a.ticket, 0, 0, 0, nil); }

- (void)start:(WFAct *)a {
    WFPanel *s = self.panel; double now = CACurrentMediaTime();
    if (![self lives:a]) return;
    void (^later)(void) = ^{ in_s(EVERY, ^{ [self start:a]; }); };
    if (now - s.person < PERSON) { later(); return; }
    bool waits = a.kind == WAIT;
    if (s.stands_still) { [self end:a how:NOT_READY say:@"the page waits for an answer to its question"]; return; }
    if (!waits && (s.trouble || s.hidden || (s.page.hidden && !s.loads_now) || s.hung)) { [self end:a how:NOT_READY say:s.hidden ? @"the panel is not shown" : @"there is no page"]; return; }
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
    wf_ask(self.panel.page, info, @(HAS_JS), @{ @"id": a.on, @"from": @0 }, wf_world(), ^(NSDictionary *r) {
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
        wf_ask(self.panel.page, f, @(HOLDS_JS), @{ @"id": a.on, @"other": found[@"name"], @"from": @0, @"top": @(f == nil) }, wf_world(), ^(id r) { then([r isKindOfClass:NSNumber.class] && [r boolValue]); });
    });
}
// An act for a place means what stands there when it is asked for, not what the acts before it bring there.
- (void)pin:(WFAct *)a {
    WFPanel *s = self.panel;
    if (a.read < s.first || s.loads_now || s.page.hidden || s.hidden || s.stands_still || !NSPointInRect(a.at, s.page.bounds)) return;
    [self same:a then:^(bool yes) { if (yes) [self ask_plan:a then:^(NSDictionary *r) { if (!a.must) a.must = r[@"must"]; }]; }];
}
- (void)ask_plan:(WFAct *)a then:(void (^)(NSDictionary *))then {
    NSString *kind = a.of ? @"drop" : @[@"click", @"click", @"hover", @"type", @"", @"choose", @"scroll", @"", @"right", @"drag"][a.kind];
    uint32_t look = self.panel.looks + 1;
    wf_ask(self.panel.page, a.frame, @(PLAN_JS), @{ @"id": a.on, @"from": @0, @"kind": kind, @"fixed": @(a.fixed), @"read": a.fixed ? @(-1) : @(a.read), @"look": @(look), @"must": a.must ?: NSNull.null, @"loose": @(a.read > self.changed), @"still": @(a.still), @"seen": @(a.read), @"top": @(a.frame == nil) }, wf_world(), ^(NSDictionary *r) {
        // What `Gone` says counts as read.
        if ([r[@"told"] boolValue]) self.panel.looks = MAX(self.panel.looks, look);
        [self numbers:r of:a];
        then(r);
    });
}
- (void)use:(WFAct *)a {
    if (a.kind == DRAG) { [self drag:a]; return; }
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
    wf_ask(self.panel.page, f, @(AROUND_JS), @{ @"from": @0, @"k": w[1], @"count": w[2], @"x": @(at.x), @"y": @(at.y), @"still": @(a.still), @"top": @(f == nil) }, wf_world(), ^(NSDictionary *r) {
        if (![self lives:a]) return;
        if (!r || r[@"why"]) { [self end:a how:r ? [r[@"why"] intValue] : NOT_READY say:r[@"say"]]; return; }
        double x = [r[@"w"] doubleValue], y = [r[@"h"] doubleValue];
        [self out:a from:i + 1 at:NSMakePoint([r[@"x"] doubleValue], [r[@"y"] doubleValue]) box:NSMakeRect(b.origin.x * x, b.origin.y * y, b.size.width * x, b.size.height * y) then:then];
    });
}
- (void)guard:(id)frame for:(NSString *)name on:(bool)on then:(void (^)(void))then {
    WKWebView *p = self.panel.page; WKFrameInfo *f = frame == NSNull.null ? nil : frame;
    if (!p) { then(); return; }
    wf_ask(p, f, @(PICKERS_JS), @{ @"on": @(on), @"drags": @(on && self.all.firstObject.kind == DRAG) }, WKContentWorld.pageWorld, ^(id r) {});
    wf_ask(p, f, @(GUARD_JS), @{ @"on": @(on), @"drags": @(on && self.all.firstObject.kind == DRAG), @"id": name, @"from": @0, @"top": @(f == nil) }, wf_world(), ^(id r) { then(); });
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
    [p agent:wf_mouse(NSEventTypeMouseMoved, p, at, 0)];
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
    bool right = a.kind == RIGHT;
    for (int n = 1; n <= (a.kind == TWICE ? 2 : 1); n++) { [p agent:wf_mouse(right ? NSEventTypeRightMouseDown : NSEventTypeLeftMouseDown, p, at, n)]; [p agent:wf_mouse(right ? NSEventTypeRightMouseUp : NSEventTypeLeftMouseUp, p, at, n)]; }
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
    if (a.kind == TYPE) [self script:a js:@(TYPE_JS) with:@{ @"id": a.on, @"text": a.text, @"add": @(a.a != 0) }];
    else if (a.kind == CHOOSE) [self script:a js:@(CHOOSE_JS) with:@{ @"id": a.on, @"text": a.text }];
    else if (a.kind == HOVER) [self script:a js:@(HOVER_JS) with:@{ @"id": a.on }];
    else [self settle:a];
}
- (void)scroll:(WFAct *)a { [self script:a js:@(SCROLL_JS) with:@{ @"id": a.on, @"right": @(a.a), @"down": @(a.b) }]; }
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
    // A choice is the click of a person, also for the page: it may add a place to the history then.
    if (a.kind == CHOOSE) [self.panel.page callAsyncJavaScript:js arguments:all inFrame:a.frame inContentWorld:wf_world() completionHandler:^(id r, NSError *e) { done(e ? nil : r); }];
    else wf_ask(self.panel.page, a.frame, js, all, wf_world(), done);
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
    void (^ask)(void (^)(NSDictionary *)) = ^(void (^then)(NSDictionary *)) { if (s.first != a.first) then(nil); else wf_ask(s.page, a.frame, @(CAME_JS), @{}, wf_world(), then); };
    ask(^(NSDictionary *r) {
        if (![self lives:a]) return;
        if (a.shut || [r[@"shut"] boolValue]) { [self end:a how:CANNOT say:@"it opens a menu or a window of macOS: that was stopped"]; return; }
        if ([r[@"hit"] length] && (a.kind == CLICK || a.kind == TWICE || a.kind == RIGHT)) { [self end:a how:COVERED say:r[@"hit"]]; return; }
        if ([r[@"nodrop"] boolValue]) { [self end:a how:CANNOT say:@"nothing takes it there"]; return; }
        if (s.stands_still) { [self end:a how:DONE say:@"" after:a.before]; return; }
        if (a.kind == KEYS && [self key:a heard:!r || [r[@"heard"] boolValue] since:since]) return;
        wf_words(s, true, ^(NSString *words, uint32_t look) {
            if (![self lives:a]) return;
            // Another page was on its way while this one was read.
            if ((s.goes_soon || s.loads_now) && CACurrentMediaTime() - since < AT_MOST) { [self settle:a since:since]; return; }
            NSString *idle = a.kind == RIGHT && [r[@"unused"] boolValue] ? @"the page has no menu of its own there" : a.unused ? @"the page shows no sign of using this key" : nil;
            if (idle && ![self moved:a] && [words isEqual:a.before]) { [self end:a how:CANNOT say:idle]; return; }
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
    else wf_ask(s.page, nil, @(THERE_JS), @{ @"from": @0, @"text": a.text }, wf_world(), ^(NSDictionary *r) { if (r[@"why"] && [self lives:a]) [self end:a how:CANNOT say:r[@"say"]]; else found([r[@"there"] boolValue]); });
}
- (bool)moved:(WFAct *)a { WKWebView *p = self.panel.page; return a.address && (![a.address isEqual:p.URL.absoluteString ?: @""] || a.page != p.backForwardList.currentItem.hash); }
- (void)end:(WFAct *)a how:(int)how say:(NSString *)say { [self end:a how:how say:say after:nil]; }
- (void)end:(WFAct *)a how:(int)how say:(NSString *)say after:(NSString *)after { [self end:a how:how say:say after:after look:how == GONE ? self.panel.looks : 0]; }
- (void)end:(WFAct *)a how:(int)how say:(NSString *)say after:(NSString *)after look:(uint32_t)look {
    if (![self lives:a]) return;
    WFPanel *s = self.panel;
    if (a.of) { a = a.of; if (how != COVERED && how != NOT_READY) say = say.length ? [@"where it goes: " stringByAppendingString:say] : @"where it goes"; }
    a.over = true;
    [self let_go:a];
    [self.all removeObjectAtIndex:0];
    bool other = [self moved:a];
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
- (bool)agent_works { return self.hands.works || ((WFBrowser *)self.page).owed; }
- (void)agent_handled { [self.hands unguard]; }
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
    NSArray<NSString *> *t = [wf_text(text, len) componentsSeparatedByString:@"\x1f"];
    if (kind == FIND) { wf_find_words(wf_find(window, n), ticket, t.count > 1 ? t[1] : @"", a != 0); return; }
    WFAct *act = [WFAct new];
    act.ticket = ticket; act.read = read; act.asks = asks && kind != WAIT; act.kind = (int)kind; act.at = NSMakePoint(x, y); act.a = a; act.b = b; act.on = t[0]; act.text = t.count > 1 ? t[1] : @"";
    act.fixed = !act.on.length && x >= 0 && kind != WAIT && kind != KEYS;
    if (kind == DRAG) {
        WFAct *to = act.to = [WFAct new];
        to.of = act; to.kind = DRAG; to.read = read; to.at = NSMakePoint(a, b); to.on = act.text; to.fixed = !to.on.length;
    }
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
