// What a screen reader finds. `ui` has an element for each place, without anything in it, and macOS would put all pages behind the last words of `ui`.
// So the page is the child of the element at its place. Without the class of `ui` all stays as macOS does it.
#include "widget.h"
#include <objc/runtime.h>

static NSArray *(*own)(id, SEL);

static NSArray *children(id e, SEL s) {
    NSArray *all = own(e, s);
    if (all.count || ![[e accessibilityRole] isEqual:NSAccessibilityGroupRole]) return all;
    id up = [e accessibilityParent];
    while (up && ![up isKindOfClass:NSView.class]) up = [up accessibilityParent];
    WFPlace *p = wf_place_at(up, [e accessibilityFrame]);
    return p ? @[p.page] : all;
}
void wf_join_pages(void) {
    static bool tried; if (tried) return;
    tried = true;
    Method m = class_getInstanceMethod(NSClassFromString(@"UiA11yElement"), @selector(accessibilityChildren));
    if (m) own = (NSArray *(*)(id, SEL))method_setImplementation(m, (IMP)children);
}

@implementation WFPlace (Access)
- (id)accessibilityParent { id e = own && !self.hidden ? wf_element_of(self) : nil; return e ?: [super accessibilityParent]; }
- (NSArray *)accessibilityChildren { return own && !self.hidden && wf_element_of(self) ? @[] : [super accessibilityChildren]; }
@end
