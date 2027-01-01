// Pictures: of a widget that is open, or of a page in a window that is never opened.
#include "widget.h"
#import <CommonCrypto/CommonDigest.h>
#import <ImageIO/ImageIO.h>
#import <QuartzCore/QuartzCore.h>

// A page is at rest when it looked the same for `STILL` seconds and `LOOKS` looks, and asks the web for nothing. On a busy machine looks are rare, and two can be the same by chance.
// All others get the time the app gives them. `ANSWERS` is for the picture itself: a page with an endless script never gives one.
static const double EVERY = 0.1, STILL = 0.5, ANSWERS = 2;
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

// An element with the name `fonts` hides `document.fonts`, also from our scripts. So these come from the prototype.
#define OWN_JS @"const own=k=>Reflect.get(Document.prototype,k,document);"

// The fonts that did not load, which no event tells. Then the color behind the page, in numbers.
static NSString *const LAST_JS =
    OWN_JS "const all=[];for(const f of own('fonts'))if(f.status==='error')all.push('font '+f.family);"
     "const c=own('createElement').call(document,'canvas').getContext('2d',{willReadFrequently:true});c.fillStyle=dark?'#000':'#fff';c.fillRect(0,0,1,1);c.fillStyle=color;c.fillRect(0,0,1,1);"
     "return [all,...c.getImageData(0,0,1,1).data]";

@interface WFShot : NSObject
@property (nonatomic, weak) WFSlot *slot;
@property (nonatomic) NSString *color;
@property (nonatomic) double same_since;
@property (nonatomic) NSData *look;
@property (nonatomic) int same;
@property (nonatomic) bool done, last, loaded;
@end

@implementation WFShot
- (void)in:(double)seconds do:(void (^)(void))f {
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(MAX(seconds, 0) * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{ if (!self.done && self.slot && !self.slot.dead) f(); });
}
- (void)end:(int)why png:(NSData *)png size:(NSSize)size {
    if (self.done) return;
    self.done = true;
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
- (bool)busy {
    WKWebView *p = self.slot.page;
    return [p respondsToSelector:NSSelectorFromString(@"_networkRequestsInProgress")] && [[p valueForKey:@"_networkRequestsInProgress"] boolValue];
}

// Two frames between two looks: a page that had no time to move is not one at rest. Older systems do not show an animation of CSS in such a look, so the page is asked too.
- (void)watch {
    if (!self.slot.ready) { [self in:EVERY do:^{ [self watch]; }]; return; }
    [self.slot.page callAsyncJavaScript:OWN_JS "await new Promise(f=>requestAnimationFrame(()=>requestAnimationFrame(f)));"
     "return own('readyState')!=='complete'||own('fonts').status!=='loaded'?0:own('getAnimations').call(document).some(a=>a.playState==='running'&&a.timeline===own('timeline'))?1:2" arguments:nil inFrame:nil inContentWorld:wf_world() completionHandler:^(NSNumber *now, NSError *e) {
        if (self.last || self.done || !self.slot || self.slot.dead) return;
        self.loaded = now.intValue;
        if (!self.loaded) { [self in:EVERY do:^{ [self watch]; }]; return; }
        [self snapshot:@(MIN(LOOK, NSWidth(self.slot.box.bounds))) then:^(CGImageRef i) { [self compare:i moves:now.intValue == 1]; }];
    }];
}
- (void)compare:(CGImageRef)i moves:(bool)moves {
    if (self.last) return;
    NSMutableData *look = [NSMutableData dataWithLength:CC_SHA256_DIGEST_LENGTH];
    NSData *bits = i ? CFBridgingRelease(CGDataProviderCopyData(CGImageGetDataProvider(i))) : nil;
    CC_SHA256(bits.bytes, (CC_LONG)bits.length, look.mutableBytes);
    NSSize size = self.slot.box.bounds.size;
    [look appendBytes:&size length:sizeof size];
    double t = CACurrentMediaTime();
    if (moves || ![look isEqual:self.look]) { self.look = look; self.same_since = t; self.same = 0; }
    self.same++;
    if (self.same >= LOOKS && t - self.same_since >= STILL && !self.busy) { [self take:READY]; return; }
    [self in:EVERY do:^{ [self watch]; }];
}

- (void)time_is_up {
    if (self.last) return;
    bool busy = self.loaded && self.busy;
    if (busy) for (NSString *address in self.slot.loads.allValues) wf_line(self.slot, @"open", address);
    [self take:!self.loaded ? TIME_UP : busy ? WAITING : IS_MOVING];
}

- (void)take:(int)why {
    if (self.last) return;
    self.last = true;
    WFSlot *s = self.slot;
    [self in:ANSWERS do:^{ [self end:NO_ANSWER png:nil size:NSZeroSize]; }];
    [s.page callAsyncJavaScript:LAST_JS arguments:@{ @"color": self.color, @"dark": @([s.page.appearance.name isEqual:NSAppearanceNameDarkAqua]) } inFrame:nil inContentWorld:wf_world() completionHandler:^(id found, NSError *e) {
        if (self.done || !self.slot || self.slot.dead) return;
        NSArray *a = [found isKindOfClass:NSArray.class] ? found : @[@[], @255, @255, @255];
        for (NSString *what in a[0]) wf_missing(self.slot, what);
        NSSize size = self.slot.box.bounds.size;
        [self snapshot:nil then:^(CGImageRef i) { [self encode:i on:a size:size why:why]; }];
    }];
}
// The widget has no background of its own: the picture shows that of the app behind it.
- (void)encode:(CGImageRef)i on:(NSArray *)color size:(NSSize)size why:(int)why {
    if (!i) { [self end:NO_ANSWER png:nil size:NSZeroSize]; return; }
    CGImageRetain(i);
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{ @autoreleasepool {
        size_t w = CGImageGetWidth(i), h = CGImageGetHeight(i);
        CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
        CGContextRef c = CGBitmapContextCreate(NULL, w, h, 8, 0, space, (uint32_t)kCGImageAlphaNoneSkipLast);
        CGContextSetRGBFillColor(c, [color[1] doubleValue] / 255, [color[2] doubleValue] / 255, [color[3] doubleValue] / 255, 1);
        CGContextFillRect(c, CGRectMake(0, 0, w, h));
        CGContextDrawImage(c, CGRectMake(0, 0, w, h), i);
        CGImageRef whole = CGBitmapContextCreateImage(c);
        NSMutableData *png = [NSMutableData new];
        CGImageDestinationRef d = CGImageDestinationCreateWithData((__bridge CFMutableDataRef)png, CFSTR("public.png"), 1, NULL);
        CGImageDestinationAddImage(d, whole, NULL);
        bool good = CGImageDestinationFinalize(d);
        CFRelease(d); CGImageRelease(whole); CGContextRelease(c); CGColorSpaceRelease(space); CGImageRelease(i);
        dispatch_async(dispatch_get_main_queue(), ^{ [self end:good ? why : NO_ANSWER png:good ? png : nil size:size]; });
    } });
}
@end

// What a page that nobody sees asks the web for, also in its frames and workers. A request that the page itself gave up never ends here.
// So these are only names, and `busy` says if there is one at all.
@interface WFSlot (Loads) @end
@implementation WFSlot (Loads)
- (void)webView:(WKWebView *)w resourceLoad:(id)load didSendRequest:(NSURLRequest *)r {
    NSString *a = r.URL.absoluteString;
    if (self.loads.count < MOST_MISSING && a) self.loads[[load valueForKey:@"resourceLoadID"]] = a;
}
- (void)webView:(WKWebView *)w resourceLoad:(id)load didCompleteWithError:(NSError *)e response:(NSURLResponse *)r {
    [self.loads removeObjectForKey:[load valueForKey:@"resourceLoadID"]];
    bool refused = [r isKindOfClass:NSHTTPURLResponse.class] && ((NSHTTPURLResponse *)r).statusCode >= 400;
    if ((refused || (e && e.code != NSURLErrorCancelled)) && !self.dead) wf_missing(self, [[load valueForKey:@"originalURL"] absoluteString]);
}
@end
void wf_follow_loads(WFSlot *s) {
    SEL set = NSSelectorFromString(@"_setResourceLoadDelegate:");
    Class load = NSClassFromString(@"_WKResourceLoadInfo");
    if (![s.page respondsToSelector:set] || ![load instancesRespondToSelector:NSSelectorFromString(@"resourceLoadID")] || ![load instancesRespondToSelector:NSSelectorFromString(@"originalURL")]) return;
    s.loads = [NSMutableDictionary new];
    ((void (*)(id, SEL, id))[s.page methodForSelector:set])(s.page, set, s);
}

// A page can say this too, as often and as long as it likes.
void wf_missing(WFSlot *s, NSString *what) {
    if (!s.missing) s.missing = [NSMutableSet new];
    if (!what || s.missing.count >= MOST_MISSING) return;
    if (what.length > LONGEST_MISSING) what = [[what substringToIndex:LONGEST_MISSING] stringByAppendingString:@"..."];
    if ([s.missing containsObject:what]) return;
    [s.missing addObject:what];
    wf_line(s, @"error", [@"not loaded: " stringByAppendingString:what]);
}

void webferatu_picture(uint64_t window, uint32_t n, float within, const uint8_t *color, size_t len) { @autoreleasepool {
    WFSlot *s = wf_find(window, n);
    if (!s || s.dead) return;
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
