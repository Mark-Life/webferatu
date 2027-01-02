// What an agent and a person see of a page: a tree in words, a picture, and what stands at a point.
// The scripts run in a world of their own: the page can neither find nor change them. What they read is still what the page says of itself.
#include "panel.h"
#include "eyes_js.h"
#import <QuartzCore/QuartzCore.h>

// A page is at rest when it asked the web for nothing for `QUIET` seconds. One that loads gets `LOADS`, another `AT_MOST`. A request older than that is one that stays open.
static const double QUIET = 0.5, AT_MOST = 3, LOADS = 10, EVERY = 0.1, ANSWERS = 4;
// Letters of the whole tree, frames, and how deep these may stand in each other. `BLOCK`: names kept free while the page answers.
enum { LETTERS = 30000, FRAMES = 30, DEEP = 5, BLOCK = 5000 };

// WebKit tells which frames a page has, in the order in which the page counts them. nil: an old WebKit, or the two do not agree.
void wf_frames(WKWebView *p, void (^then)(id)) {
    SEL get = NSSelectorFromString(@"_frames:");
    if ([p respondsToSelector:get]) ((void (*)(id, SEL, void (^)(id)))[p methodForSelector:get])(p, get, then); else then(nil);
}
id wf_child(id node, NSNumber *k, NSNumber *count) {
    NSArray *all = [node respondsToSelector:@selector(childFrames)] ? [node valueForKey:@"childFrames"] : nil;
    return all.count == count.unsignedIntegerValue && k.unsignedIntegerValue < all.count ? all[k.unsignedIntegerValue] : nil;
}
WKFrameInfo *wf_info(id node) { return [node respondsToSelector:@selector(info)] ? [node valueForKey:@"info"] : nil; }

static uint32_t take_names(WFPanel *s) { uint32_t from = s.names; s.names += BLOCK; return from; }
static void used_names(WFPanel *s, uint32_t from, NSNumber *last) { if (last && s.names == from + BLOCK) s.names = last.unsignedIntValue; }

// One `see`.
@interface WFLook : NSObject
@property (nonatomic, weak) WFPanel *panel;
@property (nonatomic) uint32_t ticket;
@property (nonatomic) double began;
@property (nonatomic) NSMutableArray<NSString *> *lines;
@property (nonatomic) long left, frames;
@property (nonatomic) bool cut, done;
// Counts the looks that the agent reads, so what this one says of each name is kept. 0: it does not read it.
@property (nonatomic) uint32_t number;
// Only the words are wanted, without a picture.
@property (nonatomic) void (^then)(NSString *, uint32_t);
@end
@implementation WFLook
- (void)in:(double)t do:(void (^)(void))f { dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(t * NSEC_PER_SEC)), dispatch_get_main_queue(), f); }
- (void)end:(NSData *)png size:(NSSize)size {
    if (self.done) return;
    self.done = true;
    NSString *text = [self.lines componentsJoinedByString:@"\n"] ?: @"";
    if (self.then) self.then(text, self.number);
    else if (self.panel && !self.panel.dead) wf_sight(self.panel, SAW, self.ticket, size.width, size.height, (self.cut ? 1 : 0) | (self.lines || self.panel.page.hidden ? 0 : 2) | (self.lines ? (uint64_t)self.number << 2 : 0), text, png);
}
- (bool)rests {
    WFPanel *s = self.panel; double now = CACurrentMediaTime(), waited = now - self.began;
    if (s.loads_now || s.trouble) return waited > LOADS || (s.trouble && !s.loads_now);
    bool open = s.goes_soon;
    for (NSNumber *t in s.loads.allValues) open |= now - t.doubleValue < AT_MOST;
    return waited > AT_MOST || (!open && now - s.asked_web > QUIET);
}
- (void)wait {
    if (!self.panel || self.panel.dead) return;
    if (!self.rests) { [self in:EVERY do:^{ [self wait]; }]; return; }
    WKWebView *p = self.panel.page;
    if (p.hidden) { [self end:nil size:NSZeroSize]; return; }
    self.number = ++self.panel.looks;
    [self look:p];
}
- (void)look:(WKWebView *)p {
    [self in:ANSWERS do:^{ [self end:nil size:NSZeroSize]; }];
    wf_frames(p, ^(id root) { [self read:nil node:root deep:0 then:^(NSArray *lines) {
        self.lines = [lines mutableCopy];
        if (self.then) { [self end:nil size:NSZeroSize]; return; }
        wf_shoot(p, p.bounds, ^(NSData *png, NSSize size) { [self end:png size:size]; });
    }]; });
}
- (void)read:(WKFrameInfo *)f node:(id)node deep:(int)deep then:(void (^)(NSArray *))then {
    WFPanel *s = self.panel;
    if (!s.page || s.dead) return;
    uint32_t from = take_names(s);
    wf_ask(s.page, f, @(TREE_JS), @{ @"from": @(from), @"most": @(MAX(self.left, 0)), @"look": @(self.number) }, wf_world(), ^(NSDictionary *r) {
        if (!r) { then(f ? @[] : nil); return; }
        used_names(s, from, r[@"next"]);
        self.cut |= [r[@"cut"] boolValue];
        self.left = [r[@"left"] longValue];
        [self fill:[r[@"out"] mutableCopy] from:[r[@"frames"] mutableCopy] count:r[@"count"] node:node deep:deep then:then];
    });
}
// From the last to the first, so the lines that are not yet done keep their numbers.
- (void)fill:(NSMutableArray *)lines from:(NSMutableArray *)frames count:(NSNumber *)count node:(id)node deep:(int)deep then:(void (^)(NSArray *))then {
    NSArray *last = frames.lastObject;
    if (!last || self.done) { then(lines); return; }
    [frames removeLastObject];
    id child = wf_child(node, last[1], count);
    void (^next)(void) = ^{ [self fill:lines from:frames count:count node:node deep:deep then:then]; };
    if (!child || deep >= DEEP || ++self.frames > FRAMES) { next(); return; }
    NSUInteger at = [last[0] unsignedIntegerValue]; NSString *line = lines[at];
    NSString *by = [line substringToIndex:[line rangeOfString:@"f"].location];
    NSString *address = wf_info(child).request.URL.absoluteString ?: @"";
    lines[at] = [NSString stringWithFormat:@"%@ %@", line, address.length > 300 ? [address substringToIndex:300] : address];
    [self read:wf_info(child) node:child deep:deep + 1 then:^(NSArray *inner) {
        NSMutableArray *all = [NSMutableArray new];
        for (NSString *l in inner) [all addObject:[NSString stringWithFormat:@"%@  %@", by, l]];
        [lines insertObjects:all atIndexes:[NSIndexSet indexSetWithIndexesInRange:NSMakeRange(at + 1, all.count)]];
        next();
    }];
}
@end

void wf_shoot(WKWebView *p, NSRect r, void (^then)(NSData *, NSSize)) {
    WKSnapshotConfiguration *c = [WKSnapshotConfiguration new];
    c.rect = NSIntersectionRect(r, p.bounds);
    if (NSIsEmptyRect(c.rect)) { then(nil, NSZeroSize); return; }
    [p takeSnapshotWithConfiguration:c completionHandler:^(NSImage *i, NSError *e) {
        CGImageRef image = [i CGImageForProposedRect:NULL context:nil hints:nil];
        if (image) wf_encode(image, @[@[], @255, @255, @255], ^(NSData *png) { then(png, c.rect.size); }); else then(nil, NSZeroSize);
    }];
}

// `move` and `by`: where the frame stands in the panel, and how large one of its points is there.
static void at(WFPanel *s, WKFrameInfo *f, id node, NSPoint p, NSPoint move, NSSize by, bool full, int deep, void (^then)(NSDictionary *, WKFrameInfo *)) {
    uint32_t from = full ? take_names(s) : 0;
    wf_ask(s.page, f, @(AT_JS), @{ @"x": @(p.x), @"y": @(p.y), @"full": @(full), @"top": @(f == nil), @"from": @(from) }, wf_world(), ^(NSDictionary *r) {
        if (full) used_names(s, from, [r isKindOfClass:NSDictionary.class] ? r[@"next"] ?: @(from) : @(from));
        if (![r isKindOfClass:NSDictionary.class]) { then(nil, f); return; }
        if (!r[@"inner"]) {
            NSArray *b = r[@"box"]; NSMutableDictionary *found = [r mutableCopy];
            found[@"rect"] = [NSValue valueWithRect:NSMakeRect([b[0] doubleValue] * by.width + move.x, [b[1] doubleValue] * by.height + move.y, [b[2] doubleValue] * by.width, [b[3] doubleValue] * by.height)];
            then(found, f);
            return;
        }
        NSPoint o = NSMakePoint([r[@"out"][0] doubleValue], [r[@"out"][1] doubleValue]); NSSize z = NSMakeSize([r[@"scale"][0] doubleValue], [r[@"scale"][1] doubleValue]);
        void (^go_in)(id) = ^(id parent) {
            id child = wf_child(parent, r[@"inner"], r[@"count"]);
            if (!child || deep >= DEEP || z.width <= 0 || z.height <= 0) { then(nil, f); return; }
            at(s, wf_info(child), child, NSMakePoint((p.x - o.x) / z.width, (p.y - o.y) / z.height), NSMakePoint(move.x + o.x * by.width, move.y + o.y * by.height), NSMakeSize(by.width * z.width, by.height * z.height), full, deep + 1, then);
        };
        if (node) go_in(node); else wf_frames(s.page, go_in);
    });
}
void wf_at(WFPanel *s, NSPoint p, bool full, void (^then)(NSDictionary *, WKFrameInfo *)) { at(s, nil, nil, p, NSZeroPoint, NSMakeSize(1, 1), full, 0, then); }

void wf_source(WFPanel *s, NSArray *path, WKFrameInfo *f, void (^then)(NSArray *)) {
    wf_ask(s.page, f, @(SOURCE_JS), @{ @"path": path ?: @[] }, WKContentWorld.pageWorld, ^(NSArray *r) {
        bool good = [r isKindOfClass:NSArray.class] && r.count == 4 && [r[0] isKindOfClass:NSString.class] && [r[1] isKindOfClass:NSString.class] && [r[2] isKindOfClass:NSNumber.class] && [r[3] isKindOfClass:NSNumber.class];
        then(good && ([r[0] length] || [r[1] length]) && [r[0] length] <= 200 && [r[1] length] <= 2000 ? r : nil);
    });
}

// The console of the page, in all its frames. A window that it opens has the same handler, so each message is for the panel that it came from.
@interface WFEars : NSObject <WKScriptMessageHandler> @end
@implementation WFEars
- (void)userContentController:(WKUserContentController *)c didReceiveScriptMessage:(WKScriptMessage *)m {
    WFPanel *s = [m.webView isKindOfClass:WFBrowser.class] ? ((WFBrowser *)m.webView).panel : nil;
    NSRange colon = [m.body isKindOfClass:NSString.class] ? [m.body rangeOfString:@":"] : NSMakeRange(NSNotFound, 0);
    if (!s || s.dead || colon.location == NSNotFound || ![@[@"log", @"info", @"warn", @"error", @"debug"] containsObject:[m.body substringToIndex:colon.location]]) return;
    if ([m.body hasPrefix:@"error:not loaded: "]) wf_missing(s, [m.body substringFromIndex:18]); else wf_note(s, LINE, 0, 0, 0, 0, m.body);
}
@end
void wf_listen(WKWebViewConfiguration *c) {
    static WFEars *ears; if (!ears) ears = [WFEars new];
    [c.userContentController addScriptMessageHandler:ears contentWorld:WKContentWorld.pageWorld name:@"webferatuConsole"];
    [c.userContentController addUserScript:[[WKUserScript alloc] initWithSource:@"(()=>{" SECRET_JS "})()" injectionTime:WKUserScriptInjectionTimeAtDocumentStart forMainFrameOnly:NO inContentWorld:wf_world()]];
    [c.userContentController addUserScript:[[WKUserScript alloc] initWithSource:@"(()=>{" WF_CONSOLE("webferatuConsole") "})()" injectionTime:WKUserScriptInjectionTimeAtDocumentStart forMainFrameOnly:NO inContentWorld:WKContentWorld.pageWorld]];
}

@implementation WFPanel (Requests)
- (void)webView:(WKWebView *)w resourceLoad:(id)load didSendRequest:(NSURLRequest *)r { self.asked_web = CACurrentMediaTime(); self.loads[[load valueForKey:@"resourceLoadID"]] = @(self.asked_web); }
- (void)webView:(WKWebView *)w resourceLoad:(id)load didCompleteWithError:(NSError *)e response:(NSURLResponse *)r {
    self.asked_web = CACurrentMediaTime();
    [self.loads removeObjectForKey:[load valueForKey:@"resourceLoadID"]];
    bool refused = [r isKindOfClass:NSHTTPURLResponse.class] && ((NSHTTPURLResponse *)r).statusCode >= 400;
    if ((refused || (e && e.code != NSURLErrorCancelled)) && !self.dead) wf_missing(self, [[load valueForKey:@"originalURL"] absoluteString]);
}
@end
void wf_follow_requests(WFPanel *s) {
    SEL set = NSSelectorFromString(@"_setResourceLoadDelegate:"); Class load = NSClassFromString(@"_WKResourceLoadInfo");
    s.loads = [NSMutableDictionary new];
    if ([s.page respondsToSelector:set] && [load instancesRespondToSelector:NSSelectorFromString(@"resourceLoadID")] && [load instancesRespondToSelector:NSSelectorFromString(@"originalURL")])
        ((void (*)(id, SEL, id))[s.page methodForSelector:set])(s.page, set, s);
}

void wf_words(WFPanel *s, bool told, void (^then)(NSString *, uint32_t)) {
    WFLook *l = [WFLook new];
    l.panel = s; l.left = LETTERS; l.then = then; l.number = told ? ++s.looks : 0;
    [l look:s.page];
}

void webferatu_see(uint64_t window, uint32_t n, uint32_t ticket) { @autoreleasepool {
    WFPlace *s = wf_find(window, n);
    if (![s isKindOfClass:WFPanel.class]) return;
    WFLook *l = [WFLook new];
    l.panel = (WFPanel *)s; l.ticket = ticket; l.began = CACurrentMediaTime(); l.left = LETTERS;
    [l wait];
} }
