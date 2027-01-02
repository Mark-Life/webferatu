// The accessibility tree of another program, through macOS, as a screen reader gets it. Only for a program that may: GitHub's computers allow it.
#include <ApplicationServices/ApplicationServices.h>
#include <stdint.h>
#include <stdio.h>
#include <unistd.h>

static void text(AXUIElementRef e, CFStringRef what, const char *name) {
    CFTypeRef v = NULL; char s[300];
    if (AXUIElementCopyAttributeValue(e, what, &v) || !v) return;
    if (CFGetTypeID(v) == CFStringGetTypeID() && CFStringGetLength(v) && CFStringGetCString(v, s, sizeof s, kCFStringEncodingUTF8)) printf(" %s=\"%s\"", name, s);
    CFRelease(v);
}
static void show(AXUIElementRef e, int deep) {
    CFTypeRef v = NULL; CGPoint p = {0}; CGSize z = {0};
    printf("%*s", deep * 2, "");
    text(e, kAXRoleAttribute, "role"); text(e, kAXTitleAttribute, "title"); text(e, kAXDescriptionAttribute, "label"); text(e, kAXValueAttribute, "value");
    if (!AXUIElementCopyAttributeValue(e, kAXPositionAttribute, &v) && v) { AXValueGetValue(v, kAXValueCGPointType, &p); CFRelease(v); }
    v = NULL;
    if (!AXUIElementCopyAttributeValue(e, kAXSizeAttribute, &v) && v) { AXValueGetValue(v, kAXValueCGSizeType, &z); CFRelease(v); }
    printf(" at=%.0f,%.0f,%.0f,%.0f\n", p.x, p.y, z.width, z.height);
    v = NULL;
    if (deep > 20 || AXUIElementCopyAttributeValue(e, kAXChildrenAttribute, &v) || !v) return;
    for (CFIndex i = 0; i < CFArrayGetCount(v); i++) show((AXUIElementRef)CFArrayGetValueAtIndex(v, i), deep + 1);
    CFRelease(v);
}
uint32_t check_tree(uint32_t pid) {
    if (!AXIsProcessTrusted()) return 0;
    AXUIElementRef app = AXUIElementCreateApplication((pid_t)pid); CFTypeRef all = NULL;
    for (int i = 0; i < 100 && (AXUIElementCopyAttributeValue(app, kAXWindowsAttribute, &all) || !all || !CFArrayGetCount(all)); i++) usleep(100000);
    for (CFIndex i = 0; all && i < CFArrayGetCount(all); i++) show((AXUIElementRef)CFArrayGetValueAtIndex(all, i), 0);
    return all != NULL;
}
