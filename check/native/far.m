// What stands in the window for widgets far from the screen.
#import <AppKit/AppKit.h>
#import <WebKit/WebKit.h>
#include <stdint.h>

extern void *blood_mac_nswindow(uint64_t host);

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
