// What a screen reader finds. `ui` has an element for each place, without anything in it, and macOS would put all pages behind the last words of `ui`.
// So the page is the child of the element at its place. Without the class of `ui` all stays as macOS does it.
#include "widget.h"
#include <objc/runtime.h>

static NSArray *(*own)(id, SEL);

static WFPlace *place_at(id e) {
    if (![[e accessibilityRole] isEqual:NSAccessibilityGroupRole]) return nil;
    id up = [e accessibilityParent];
    while (up && ![up isKindOfClass:NSView.class]) up = [up accessibilityParent];
    return wf_place_at(up, [e accessibilityFrame]);
}
static NSArray *children(id e, SEL s) {
    NSArray *all = own(e, s);
    WFPlace *p = all.count ? nil : place_at(e);
    return p ? @[p.page] : all;
}
static bool joined(void) {
    static bool tried;
    if (!tried) {
        tried = true;
        Method m = class_getInstanceMethod(NSClassFromString(@"UiA11yElement"), @selector(accessibilityChildren));
        if (m) own = (NSArray *(*)(id, SEL))method_setImplementation(m, (IMP)children);
    }
    return own;
}

@implementation WFPlace (Access)
- (id)accessibilityParent { id e = joined() && !self.hidden ? wf_element_of(self) : nil; return e ?: [super accessibilityParent]; }
- (NSArray *)accessibilityChildren { return joined() && !self.hidden && wf_element_of(self) ? @[] : [super accessibilityChildren]; }
@end
