// Pictures: of a widget that is open, or of a page in a window that is never opened.
#include "widget.h"
#import <CommonCrypto/CommonDigest.h>
#import <ImageIO/ImageIO.h>
#import <QuartzCore/QuartzCore.h>

// A page is at rest when it looked the same for `STILL` seconds and `LOOKS` looks, and asked the web for nothing in that time. On a busy machine looks are rare, and two can be the same by chance.
// All others get the time the app gives them. `ANSWERS` is for the picture itself: a page with an endless script never gives one.
static const double SETTLES = 1.2, AT_MOST = 3, EVERY = 0.1, STILL = 0.5, ANSWERS = 2, LOADS = 10;
enum { READY = 0, IS_MOVING, TIME_UP, NOW, WAITING, NO_ANSWER, LOOK = 400, LOOKS = 4 };
enum { MOST_MISSING = 200, LONGEST_MISSING = 2000 };

// WebKit stops animations and slows timers in a window that nobody sees, and paints controls grey in one that is not in use.
// So this one says that it is on the screen and in use, but it is never ordered in and cannot get the keys.
@implementation WFRoom
- (BOOL)isVisible { return YES; }
- (BOOL)isKeyWindow { return YES; }
- (NSWindowOcclusionState)occlusionState { return NSWindowOcclusionStateVisible; }
- (NSScreen *)screen { return NSScreen.screens.firstObject; }
- (CGFloat)backingScaleFactor { return self.scale; }
- (BOOL)canBecomeKeyWindow { return NO; }
- (BOOL)canBecomeMainWindow { return NO; }
@end

WFRoom *wf_room(float width, float scale) {
    WFRoom *r = [[WFRoom alloc] initWithContentRect:NSMakeRect(0, 0, width, 480) styleMask:NSWindowStyleMaskBorderless backing:NSBackingStoreBuffered defer:YES];
    r.releasedWhenClosed = NO; r.excludedFromWindowsMenu = YES; r.scale = scale;
    return r;
}

// The window is in use, so a cursor in a field would blink. In a layer, `!important` is stronger than any style of the page.
NSString *const WF_NO_CURSOR = @"(()=>{const s=new CSSStyleSheet;s.replaceSync('@layer webferatu{*{caret-color:transparent!important}}');document.adoptedStyleSheets=[...document.adoptedStyleSheets,s]})()";

// An element with the name `fonts` hides `document.fonts`, also from our scripts. So these come from the prototype.
#define OWN_JS @"const own=k=>Reflect.get(Document.prototype,k,document);"

// The fonts that did not load, which no event tells. Then the color behind the page, in numbers.
static NSString *const LAST_JS =
    OWN_JS "const all=[];for(const f of own('fonts'))if(f.status==='error')all.push('font '+f.family);"
     "const c=own('createElement').call(document,'canvas').getContext('2d',{willReadFrequently:true});c.fillStyle=dark?'#000':'#fff';c.fillRect(0,0,1,1);c.fillStyle=color;c.fillRect(0,0,1,1);"
     "return [all,...c.getImageData(0,0,1,1).data]";

// The widget has no background of its own: with `color` the picture shows that of the app behind it.
void wf_encode(CGImageRef i, NSArray *color, void (^then)(NSData *)) {
    CGImageRetain(i);
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{ @autoreleasepool {
        size_t w = CGImageGetWidth(i), h = CGImageGetHeight(i);
        CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
        CGContextRef c = CGBitmapContextCreate(NULL, w, h, 8, 0, space, (uint32_t)(color ? kCGImageAlphaNoneSkipLast : kCGImageAlphaPremultipliedLast));
        if (color) { CGContextSetRGBFillColor(c, [color[1] doubleValue] / 255, [color[2] doubleValue] / 255, [color[3] doubleValue] / 255, 1); CGContextFillRect(c, CGRectMake(0, 0, w, h)); }
        CGContextDrawImage(c, CGRectMake(0, 0, w, h), i);
        CGImageRef whole = CGBitmapContextCreateImage(c);
        NSMutableData *png = [NSMutableData new];
        CGImageDestinationRef d = CGImageDestinationCreateWithData((__bridge CFMutableDataRef)png, CFSTR("public.png"), 1, NULL);
        CGImageDestinationAddImage(d, whole, NULL);
        bool good = CGImageDestinationFinalize(d);
        CFRelease(d); CGImageRelease(whole); CGContextRelease(c); CGColorSpaceRelease(space); CGImageRelease(i);
        dispatch_async(dispatch_get_main_queue(), ^{ then(good ? png : nil); });
    } });
}

@interface WFShot : NSObject
@property (nonatomic, weak) WFSlot *slot;
@property (nonatomic) NSString *color;
@property (nonatomic) double same_since;
@property (nonatomic) NSData *look;
@property (nonatomic) int same;
@property (nonatomic) uint64_t traffic;
@property (nonatomic) int restless;
@property (nonatomic) bool done, last, loaded;
// Instead of a picture for the app. `covered`: gets the picture, or NULL. `drawn`: wants none, and hears when the page was there for `SETTLES` seconds and asked for nothing, at most for `AT_MOST`.
@property (nonatomic) void (^covered)(CGImageRef, NSArray *, NSSize);
@property (nonatomic) void (^drawn)(void);
@property (nonatomic) double began, there;
@end

@implementation WFShot
- (void)in:(double)seconds do:(void (^)(void))f {
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(MAX(seconds, 0) * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{ if (!self.done && self.slot && !self.slot.dead) f(); });
}
- (void)end:(int)why png:(NSData *)png size:(NSSize)size {
    if (self.done) return;
    self.done = true;
    if (self.covered) { self.covered(NULL, nil, size); return; }
    if (self.slot && !self.slot.dead) wf_picture(self.slot, size.width, size.height, why, png ?: [NSData new]);
}
- (void)snapshot:(NSNumber *)width then:(void (^)(CGImageRef))then {
    WFSlot *s = self.slot;
    WKSnapshotConfiguration *c = [WKSnapshotConfiguration new];
    c.rect = s.box.bounds; c.snapshotWidth = width;
    [s.page takeSnapshotWithConfiguration:c completionHandler:^(NSImage *i, NSError *e) {
        if (!self.done && self.slot && !self.slot.dead) then([i CGImageForProposedRect:NULL context:nil hints:nil]);
    }];
}
// WebKit knows of requests only until the page has loaded. `loads` has the later ones too.
- (bool)busy {
    WKWebView *p = self.slot.page;
    if (self.slot.loads.count) return true;
    return [p respondsToSelector:NSSelectorFromString(@"_networkRequestsInProgress")] && [[p valueForKey:@"_networkRequestsInProgress"] boolValue];
}

// Two frames between two looks: a page that had no time to move is not one at rest. In a window of the app a page far from the screen draws none. Older systems do not show an animation of CSS in such a look, so the page is asked too.
- (void)watch {
    wf_forget_frames(self.slot);
    if (!self.slot.ready) { [self in:EVERY do:^{ [self watch]; }]; return; }
    if (self.drawn && !self.there) { self.there = CACurrentMediaTime(); [self in:AT_MOST do:^{ [self take:TIME_UP]; }]; }
    [self.slot.page callAsyncJavaScript:OWN_JS "if(draws)await new Promise(f=>requestAnimationFrame(()=>requestAnimationFrame(f)));"
     "return own('readyState')!=='complete'||own('fonts').status!=='loaded'?0:own('getAnimations').call(document).some(a=>a.playState==='running'&&a.timeline===own('timeline'))?1:2" arguments:@{ @"draws": @(self.slot.room != nil) } inFrame:nil inContentWorld:wf_world() completionHandler:^(NSNumber *now, NSError *e) {
        if (self.last || self.done || !self.slot || self.slot.dead) return;
        self.loaded = now.intValue;
        if (!self.loaded) { [self in:EVERY do:^{ [self watch]; }]; return; }
        if (self.drawn) { [self settle]; return; }
        [self snapshot:@(MIN(LOOK, NSWidth(self.slot.box.bounds))) then:^(CGImageRef i) { [self compare:i moves:now.intValue == 1]; }];
    }];
}
// A chart that grows in has its last form by then. To compare pictures, as below, costs too much while a page scrolls.
- (void)settle {
    double t = CACurrentMediaTime();
    if (!self.began || self.busy || self.traffic != self.slot.traffic) { self.began = t; self.traffic = self.slot.traffic; }
    if (t - self.began >= SETTLES) [self take:READY]; else [self in:SETTLES / 4 do:^{ [self watch]; }];
}
- (void)compare:(CGImageRef)i moves:(bool)moves {
    if (self.last) return;
    NSMutableData *look = [NSMutableData dataWithLength:CC_SHA256_DIGEST_LENGTH];
    NSData *bits = i ? CFBridgingRelease(CGDataProviderCopyData(CGImageGetDataProvider(i))) : nil;
    CC_SHA256(bits.bytes, (CC_LONG)bits.length, look.mutableBytes);
    NSSize size = self.slot.box.bounds.size;
    [look appendBytes:&size length:sizeof size];
    double t = CACurrentMediaTime();
    bool other = moves || (self.look && ![look isEqual:self.look]), asks = self.busy || self.traffic != self.slot.traffic;
    if (!self.look || other || asks) { self.look = look; self.same_since = t; self.same = 0; self.restless = other ? IS_MOVING : asks ? WAITING : TIME_UP; self.traffic = self.slot.traffic; }
    self.same++;
    if (self.same >= LOOKS && t - self.same_since >= STILL) { [self take:READY]; return; }
    [self in:EVERY do:^{ [self watch]; }];
}

- (void)time_is_up {
    if (self.last) return;
    for (NSString *address in self.slot.loads.allValues) if (address.length) wf_line(self.slot, @"open", address);
    [self take:!self.loaded ? TIME_UP : self.busy ? WAITING : self.restless ?: TIME_UP];
}

- (void)take:(int)why {
    if (self.last) return;
    self.last = true;
    if (self.drawn) { self.done = true; self.drawn(); return; }
    WFSlot *s = self.slot;
    [self in:ANSWERS do:^{ [self end:NO_ANSWER png:nil size:NSZeroSize]; }];
    [s.page callAsyncJavaScript:LAST_JS arguments:@{ @"color": self.color, @"dark": @([s.page.appearance.name isEqual:NSAppearanceNameDarkAqua]) } inFrame:nil inContentWorld:wf_world() completionHandler:^(id found, NSError *e) {
        if (self.done || !self.slot || self.slot.dead) return;
        NSArray *a = [found isKindOfClass:NSArray.class] ? found : @[@[], @255, @255, @255];
        for (NSString *what in a[0]) wf_missing(self.slot, what);
        NSSize size = self.slot.box.bounds.size;
        [self snapshot:nil then:^(CGImageRef i) {
            if (self.covered) { self.done = true; self.covered(i, a, size); } else [self encode:i on:a size:size why:why];
        }];
    }];
}
- (void)encode:(CGImageRef)i on:(NSArray *)color size:(NSSize)size why:(int)why {
    if (!i) { [self end:NO_ANSWER png:nil size:NSZeroSize]; return; }
    wf_encode(i, color, ^(NSData *png) { [self end:png ? why : NO_ANSWER png:png size:size]; });
}
@end

// What a page that nobody sees asks the web for, also in its frames and workers. A request that the page itself gave up never ends here.
// Only the end of its frame is known.
static NSString *cut(NSString *s) { return s.length > LONGEST_MISSING ? [[s substringToIndex:LONGEST_MISSING] stringByAppendingString:@"..."] : s; }
static id ask(id x, NSString *key) { return [x respondsToSelector:NSSelectorFromString(key)] ? [x valueForKey:key] : nil; }
static void add_frames(id node, NSMutableSet *all) {
    id n = ask(ask(ask(node, @"info"), @"_handle"), @"frameID");
    if (n) [all addObject:n];
    for (id child in ask(node, @"childFrames")) add_frames(child, all);
}
@interface WFSlot (Loads) @end
@implementation WFSlot (Loads)
- (void)webView:(WKWebView *)w resourceLoad:(id)load didSendRequest:(NSURLRequest *)r {
    NSNumber *n = [load valueForKey:@"resourceLoadID"];
    self.loads[n] = self.loads.count < MOST_MISSING ? cut(r.URL.absoluteString ?: @"") : @"";
    self.frames[n] = ask(ask(load, @"frame"), @"frameID");
    self.traffic++;
    if (![self.there containsObject:self.frames[n]]) wf_forget_frames(self);
}
- (void)webView:(WKWebView *)w resourceLoad:(id)load didCompleteWithError:(NSError *)e response:(NSURLResponse *)r {
    [self.loads removeObjectForKey:[load valueForKey:@"resourceLoadID"]];
    [self.frames removeObjectForKey:[load valueForKey:@"resourceLoadID"]];
    self.traffic++;
    bool refused = [r isKindOfClass:NSHTTPURLResponse.class] && ((NSHTTPURLResponse *)r).statusCode >= 400;
    if ((refused || (e && e.code != NSURLErrorCancelled)) && !self.dead) wf_missing(self, [[load valueForKey:@"originalURL"] absoluteString]);
}
@end
void wf_forget_frames(WFSlot *s) {
    SEL get = NSSelectorFromString(@"_frames:");
    if (!s.loads.count || s.dead || ![s.page respondsToSelector:get]) return;
    // A page can ask the web for thousands of things at once. One question for each would fill the memory of the app.
    if (s.asks_frames) { s.ask_again = true; return; }
    s.asks_frames = true; s.ask_again = false;
    ((void (*)(id, SEL, void (^)(id)))[s.page methodForSelector:get])(s.page, get, ^(id root) {
        s.asks_frames = false;
        if (s.dead || !s.page) return;
        NSMutableSet *now = [NSMutableSet new];
        add_frames(root, now);
        for (NSNumber *n in s.frames.allKeys) {
            if (![s.there containsObject:s.frames[n]] || [now containsObject:s.frames[n]]) continue;
            [s.loads removeObjectForKey:n]; [s.frames removeObjectForKey:n];
            s.traffic++;
        }
        s.there = now;
        if (s.ask_again) wf_forget_frames(s);
    });
}
void wf_follow_loads(WFSlot *s) {
    SEL set = NSSelectorFromString(@"_setResourceLoadDelegate:");
    Class load = NSClassFromString(@"_WKResourceLoadInfo");
    if (![s.page respondsToSelector:set] || ![load instancesRespondToSelector:NSSelectorFromString(@"resourceLoadID")] || ![load instancesRespondToSelector:NSSelectorFromString(@"originalURL")]) return;
    s.loads = [NSMutableDictionary new]; s.frames = [NSMutableDictionary new];
    ((void (*)(id, SEL, id))[s.page methodForSelector:set])(s.page, set, s);
}

// A page can say this too, as often and as long as it likes.
void wf_missing(WFPlace *s, NSString *what) {
    if (!s.missing) s.missing = [NSMutableSet new];
    if (!what || s.missing.count >= MOST_MISSING) return;
    what = cut(what);
    if ([s.missing containsObject:what]) return;
    [s.missing addObject:what];
    wf_line(s, @"error", [@"not loaded: " stringByAppendingString:what]);
}

void wf_last_picture(WFSlot *s, NSString *color, void (^then)(WFCover *)) {
    WFShot *shot = [WFShot new];
    shot.slot = s; shot.color = color;
    shot.covered = ^(CGImageRef i, NSArray *ground, NSSize size) {
        if (s.dead) return;
        if (!i) { then(nil); return; }
        wf_encode(i, nil, ^(NSData *png) { if (!s.dead) then(png ? wf_cover(png, ground, size) : nil); });
    };
    [shot take:NOW];
}

void wf_uncover_later(WFSlot *s) {
    WFShot *shot = [WFShot new]; __weak WFSlot *me = s;
    shot.slot = s; shot.drawn = ^{ [me uncover]; };
    [shot watch];
}

// Of a widget without a page: its last one.
static void stored(WFSlot *s) {
    CGImageSourceRef from = CGImageSourceCreateWithData((__bridge CFDataRef)s.cover.png, NULL);
    CGImageRef i = from ? CGImageSourceCreateImageAtIndex(from, 0, NULL) : NULL;
    NSSize size = s.cover.frame.size;
    if (i) wf_encode(i, s.cover.ground, ^(NSData *png) { wf_picture(s, size.width, size.height, png ? NOW : NO_ANSWER, png ?: [NSData new]); });
    else wf_picture(s, 0, 0, NO_ANSWER, [NSData new]);
    CGImageRelease(i);
    if (from) CFRelease(from);
}

void webferatu_picture(uint64_t window, uint32_t n, float within, const uint8_t *color, size_t len) { @autoreleasepool {
    WFSlot *s = wf_widget(window, n);
    if (s.cover) { stored(s); return; }
    if (!s || s.dead) return;
    if (within <= 0 && !s.ready) { within = LOADS; wf_follow_loads(s); }
    WFShot *shot = [WFShot new];
    shot.slot = s; shot.color = [[NSString alloc] initWithBytes:color length:len encoding:NSUTF8StringEncoding] ?: @"";
    if (within <= 0) { [shot take:NOW]; return; }
    [shot in:within do:^{ [shot time_is_up]; }];
    [shot watch];
} }

// For a program without a window of `ui`. It is not in the Dock and can never have the keys.
void webferatu_wait(double seconds) { @autoreleasepool {
    if (!NSApp) { [NSApplication sharedApplication]; [NSApp setActivationPolicy:NSApplicationActivationPolicyProhibited]; }
    NSDate *until = [NSDate dateWithTimeIntervalSinceNow:seconds];
    for (NSEvent *e; (e = [NSApp nextEventMatchingMask:NSEventMaskAny untilDate:until inMode:NSDefaultRunLoopMode dequeue:YES]);) {
        until = NSDate.distantPast;
        [NSApp sendEvent:e];
    }
} }
