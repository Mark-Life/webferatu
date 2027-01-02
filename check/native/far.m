// What stands in the window for widgets far from the screen.
#import <AppKit/AppKit.h>
#import <WebKit/WebKit.h>
#include <stdint.h>

extern void *blood_mac_nswindow(uint64_t host);
extern NSView *wf_find(uint64_t window, uint32_t n);

static uint32_t count(NSView *v, bool (^right)(NSView *)) {
    uint32_t n = right(v);
    for (NSView *x in v.subviews) n += count(x, right);
    return n;
}
static uint32_t in_window(uint64_t h, bool (^right)(NSView *)) { @autoreleasepool { return count(((__bridge NSWindow *)blood_mac_nswindow(h)).contentView, right); } }

uint32_t check_pages(uint64_t h) { return in_window(h, ^bool(NSView *v) { return [v isKindOfClass:WKWebView.class]; }); }
// How many different ones the pages have.
static uint32_t different(uint64_t h, NSString *what) {
    NSMutableSet *all = [NSMutableSet new];
    in_window(h, ^bool(NSView *v) { if ([v isKindOfClass:WKWebView.class]) [all addObject:[v valueForKeyPath:what]]; return false; });
    return (uint32_t)all.count;
}
uint32_t check_processes(uint64_t h) { return different(h, @"_webProcessIdentifier"); }
uint32_t check_pools(uint64_t h) { return different(h, @"configuration.processPool"); }
// Last pictures that can be seen now.
uint32_t check_covers(uint64_t h) { return in_window(h, ^bool(NSView *v) { return [v.className isEqual:@"WFCover"] && v.layer.contents && !NSIsEmptyRect(v.visibleRect); }); }

// The widget that was opened as number `i` of those that are there: it stands below the earlier ones.
static WKWebView *page_at(uint64_t h, uint32_t i) {
    __block uint32_t left = check_pages(h) - i; __block WKWebView *found = nil;
    in_window(h, ^bool(NSView *v) { if ([v isKindOfClass:WKWebView.class] && --left == 0) found = (WKWebView *)v; return false; });
    return found;
}
uint32_t check_focus_on(uint64_t h, uint32_t i) { @autoreleasepool { WKWebView *p = page_at(h, i); return p && [p.window makeFirstResponder:p]; } }
// From the top left of the window: x, y.
float check_where_is(uint64_t h, uint32_t i, uint32_t what) { @autoreleasepool {
    NSView *box = page_at(h, i).superview;
    NSRect r = [box convertRect:box.bounds toView:nil];
    return (float)(what ? NSHeight(box.window.contentView.frame) - NSMaxY(r) : NSMinX(r));
} }

static WKWebView *page_of(uint64_t h, uint32_t n) { return [(id)wf_find(h, n) valueForKey:@"page"]; }
void check_press(uint64_t h, uint32_t n, uint32_t kind) { @autoreleasepool {
    WKWebView *p = page_of(h, n); NSPoint at = [p convertPoint:NSMakePoint(300, 20) toView:nil]; NSInteger w = p.window.windowNumber;
    if (kind == 0) [p keyDown:[NSEvent keyEventWithType:NSEventTypeKeyDown location:at modifierFlags:0 timestamp:0 windowNumber:w context:nil characters:@"a" charactersIgnoringModifiers:@"a" isARepeat:NO keyCode:0]];
    else if (kind == 2) [p otherMouseDown:[NSEvent mouseEventWithType:NSEventTypeOtherMouseDown location:at modifierFlags:0 timestamp:0 windowNumber:w context:nil eventNumber:0 clickCount:1 pressure:1]];
    else [p rightMouseDown:[NSEvent mouseEventWithType:NSEventTypeRightMouseDown location:at modifierFlags:0 timestamp:0 windowNumber:w context:nil eventNumber:0 clickCount:1 pressure:1]];
} }
static uint32_t doing;
void check_does(uint64_t h, uint32_t n, const uint8_t *script, size_t len) { @autoreleasepool { doing++; [page_of(h, n) evaluateJavaScript:[[NSString alloc] initWithBytes:script length:len encoding:NSUTF8StringEncoding] completionHandler:^(id r, NSError *e) { doing--; }]; } }
uint32_t check_doing(void) { return doing; }
uint32_t check_clear(uint64_t h, uint32_t n) { return page_of(h, n).alphaValue > 0; }
uint32_t check_ready(uint64_t h, uint32_t n) { return [[(id)wf_find(h, n) valueForKey:@"ready"] boolValue]; }
// What AppKit tells the page and what stands on it when the mouse moves over them.
WKWebView *check_page(uint64_t h);
void check_move(uint64_t h, float x, float y) { @autoreleasepool {
    NSWindow *w = (__bridge NSWindow *)blood_mac_nswindow(h);
    NSEvent *e = [NSEvent mouseEventWithType:NSEventTypeMouseMoved location:NSMakePoint(x, NSHeight(w.contentView.frame) - y) modifierFlags:0 timestamp:NSProcessInfo.processInfo.systemUptime windowNumber:w.windowNumber context:nil eventNumber:0 clickCount:0 pressure:0];
    NSView *top = [w.contentView hitTest:[w.contentView.superview convertPoint:e.locationInWindow fromView:nil]];
    [check_page(h) mouseMoved:e];
    if (top != check_page(h)) [top mouseMoved:e];
} }

void check_button(uint64_t h, float x, float y, uint32_t kind) { @autoreleasepool {
    static NSView *held;
    NSWindow *w = (__bridge NSWindow *)blood_mac_nswindow(h);
    NSEventType t = kind == 0 ? NSEventTypeLeftMouseDown : kind == 1 ? NSEventTypeLeftMouseDragged : NSEventTypeLeftMouseUp;
    NSEvent *e = [NSEvent mouseEventWithType:t location:NSMakePoint(x, NSHeight(w.contentView.frame) - y) modifierFlags:0 timestamp:NSProcessInfo.processInfo.systemUptime windowNumber:w.windowNumber context:nil eventNumber:0 clickCount:1 pressure:kind != 2];
    if (kind == 0) { held = [w.contentView hitTest:[w.contentView.superview convertPoint:e.locationInWindow fromView:nil]]; if (held.acceptsFirstResponder) [w makeFirstResponder:held]; }
    if (kind == 0) [held mouseDown:e]; else if (kind == 1) [held mouseDragged:e]; else { [held mouseUp:e]; held = nil; }
} }
