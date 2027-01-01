// A widget far from the screen: its page ends, and its last picture stands there until the next page is drawn.
#include "widget.h"
#import <ImageIO/ImageIO.h>
#import <QuartzCore/QuartzCore.h>

// As a PNG it takes a tenth of the memory or less. It is unpacked only near the screen.
@implementation WFCover
- (BOOL)isFlipped { return YES; }
- (NSView *)hitTest:(NSPoint)p { return nil; }
static CGImageRef unpacked(NSData *png) {
    CGImageSourceRef s = CGImageSourceCreateWithData((__bridge CFDataRef)png, NULL);
    CGImageRef i = s ? CGImageSourceCreateImageAtIndex(s, 0, (__bridge CFDictionaryRef)@{ (id)kCGImageSourceShouldCacheImmediately: @YES }) : NULL;
    if (s) CFRelease(s);
    return i;
}
- (void)show:(bool)near now:(bool)seen {
    self.near = near;
    if (!near) { self.layer.contents = nil; return; }
    if (self.layer.contents) return;
    if (seen) { self.layer.contents = CFBridgingRelease(unpacked(self.png)); return; }
    if (self.busy) return;
    self.busy = true;
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{ @autoreleasepool {
        id i = CFBridgingRelease(unpacked(self.png));
        dispatch_async(dispatch_get_main_queue(), ^{ self.busy = false; if (self.near && !self.layer.contents) self.layer.contents = i; });
    } });
}
@end

WFCover *wf_cover(NSData *png, NSArray *ground, NSSize size) {
    WFCover *c = [[WFCover alloc] initWithFrame:NSMakeRect(0, 0, size.width, size.height)];
    c.wantsLayer = YES; c.layerContentsRedrawPolicy = NSViewLayerContentsRedrawNever;
    c.png = png; c.ground = ground;
    return c;
}

@implementation WFSlot (Far)
// Not before the page is there: an empty place would be worse than an old picture.
- (void)uncover {
    if (!self.cover) return;
    if (self.page && !self.ready && !self.dead) { self.eager = true; return; }
    [self.cover removeFromSuperview]; self.cover = nil;
    self.page.alphaValue = 1;
    wf_moved(self.window_id);
    if (self.size) [self tell_size:self.size];
    self.size = nil;
}
// What the page tells while the picture stands there would move the text for nothing.
- (void)tell_size:(NSArray<NSNumber *> *)a {
    if (self.cover) self.size = a; else wf_note(self, SIZE, a[0].doubleValue, a[1].doubleValue, 0, 0, nil);
}
- (void)used_by_person {
    [self stay];
    if (self.page) [self uncover];
    if (self.used) return;
    self.used = true;
    wf_note(self, TOUCHED, 0, 0, 0, 0, nil);
}
// Each `webferatu_drop` has one answer: this, or that of `leave`.
- (void)stay {
    if (!self.leaving) return;
    self.leaving = false; self.departure++;
    wf_note(self, STAYS, 0, 0, 0, 0, nil);
}
- (void)not_saved:(NSString *)why {
    [self stay];
    wf_note(self, UNSAVED, 0, 0, 0, 0, nil);
    wf_line(self, @"error", [@"webferatu: not saved, so this page does not end far from the screen: " stringByAppendingString:why]);
}
- (void)leave:(WFCover *)c {
    self.leaving = self.used = self.pressed = false;
    self.cover = c;
    if (c) [self.box addSubview:c];
    self.dead = true;
    [self unfocus];
    wf_end_page(self);
    wf_moved(self.window_id);
    wf_note(self, DROPPED, c != nil, 0, 0, 0, nil);
}
@end

void webferatu_drop(uint64_t window, uint32_t n, const uint8_t *color, size_t len) { @autoreleasepool {
    WFSlot *s = wf_widget(window, n);
    if (!s || s.dead) return;
    s.leaving = true;
    uint64_t departure = ++s.departure;
    if (s.cover || !s.ready) { [s leave:s.cover]; return; }
    wf_last_picture(s, [[NSString alloc] initWithBytes:color length:len encoding:NSUTF8StringEncoding] ?: @"", ^(WFCover *c) { if (s.leaving && s.departure == departure) [s leave:c]; });
} }

void webferatu_stay(uint64_t window, uint32_t n) { @autoreleasepool { [wf_widget(window, n) stay]; } }
