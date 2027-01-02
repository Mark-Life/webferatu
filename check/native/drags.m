// What an agent could reach in the app and in macOS: the menu bar, and a drag with the real mouse. Both are counted here, and go nowhere.
#import <AppKit/AppKit.h>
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
// From now on macOS drags nothing for this program. Gives how often it should have.
uint32_t check_drags(void) {
    static bool done;
    if (!done) class_replaceMethod(NSView.class, @selector(beginDraggingSessionWithItems:event:source:), (IMP)none, "@@:@@@");
    done = true;
    return drags;
}
