// What an agent could reach in the app and in macOS: the menu bar, and a drag with the real mouse. Both are counted here, and go nowhere.
#import <AppKit/AppKit.h>
#import <WebKit/WebKit.h>
#include <objc/runtime.h>
#include <stdint.h>

@interface CheckBar : NSObject
@property (nonatomic) uint32_t hits;
@end
@implementation CheckBar
- (void)hit:(id)s { self.hits++; }
@end
static CheckBar *bar; static NSMenu *before;
// 1: a menu bar with these keys stands there. 0: that of the app again. Gives how often one was used.
uint32_t check_menu_bar(uint32_t on) { @autoreleasepool {
    if (on && !bar) {
        bar = [CheckBar new]; before = NSApp.mainMenu;
        NSMenu *all = [NSMenu new], *one = [[NSMenu alloc] initWithTitle:@"App"];
        for (NSString *k in @[@"q", @"w", @"s", @"p", @"a", @"z", @"h", @"k"]) [one addItemWithTitle:k action:@selector(hit:) keyEquivalent:k].target = bar;
        [all addItemWithTitle:@"App" action:nil keyEquivalent:@""].submenu = one;
        NSApp.mainMenu = all;
    }
    uint32_t hits = bar.hits;
    if (!on && bar) { NSApp.mainMenu = before; bar = nil; }
    return hits;
} }

static uint32_t drags;
static id none(id v, SEL s, id items, id e, id source) { drags++; return nil; }
static void none_old(id v, SEL s, id image, NSPoint at, NSSize offset, id e, id board, id source, BOOL back) { drags++; }
#define BY_EVENT @selector(beginDraggingSessionWithItems:event:source:)
#define BY_GESTURE NSSelectorFromString(@"beginDraggingSessionWithItems:gesture:source:")
#define OLD NSSelectorFromString(@"dragImage:at:offset:event:pasteboard:source:slideBack:")
// From now on macOS drags nothing for this program. Gives how often it should have.
uint32_t check_drags(void) {
    static bool done;
    if (!done) {
        class_replaceMethod(NSView.class, BY_EVENT, (IMP)none, "@@:@@@");
        class_replaceMethod(NSView.class, BY_GESTURE, (IMP)none, "@@:@@@");
        for (Class c in @[NSView.class, NSWindow.class]) class_replaceMethod(c, OLD, (IMP)none_old, "v@:@{CGPoint=dd}{CGSize=dd}@@@B");
    }
    done = true;
    return drags;
}
WKWebView *check_page(uint64_t h);
uint32_t check_drag_ways(uint64_t h) { @autoreleasepool {
    WKWebView *p = check_page(h); uint32_t before = check_drags();
    for (NSString *way in @[NSStringFromSelector(BY_EVENT), NSStringFromSelector(BY_GESTURE)]) { SEL s = NSSelectorFromString(way); ((id (*)(id, SEL, id, id, id))[p methodForSelector:s])(p, s, @[], nil, nil); }
    ((void (*)(id, SEL, id, NSPoint, NSSize, id, id, id, BOOL))[p methodForSelector:OLD])(p, OLD, nil, NSZeroPoint, NSZeroSize, nil, nil, nil, NO);
    return drags - before;
} }
// The mouse of the person moves over the page, as AppKit tells it: to the owners of its tracking areas. Never the real mouse.
void check_hand(uint64_t h, float x, float y) { @autoreleasepool {
    WKWebView *p = check_page(h); NSWindow *w = p.window; bool told = false;
    NSEvent *e = [NSEvent mouseEventWithType:NSEventTypeMouseMoved location:NSMakePoint(x, NSHeight(w.contentView.frame) - y) modifierFlags:0 timestamp:NSProcessInfo.processInfo.systemUptime windowNumber:w.windowNumber context:nil eventNumber:0 clickCount:0 pressure:0];
    for (NSTrackingArea *t in p.trackingAreas) if ([t.owner respondsToSelector:@selector(mouseMoved:)]) { [t.owner mouseMoved:e]; told = true; }
    if (!told) [p mouseMoved:e];
} }
