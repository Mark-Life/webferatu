// Hands and eyes of the check: keys, mouse and wheel to our own window only, pictures of it, and the process of a page.
#import <AppKit/AppKit.h>
#import <WebKit/WebKit.h>
#import <QuartzCore/QuartzCore.h>
#include <dlfcn.h>
#include <objc/runtime.h>
#include <signal.h>
#include <stdint.h>

extern void *blood_mac_nswindow(uint64_t host);
static NSWindow *window(uint64_t h) { return (__bridge NSWindow *)blood_mac_nswindow(h); }

// The first widget that was opened stands above the later ones.
static WKWebView *page_in(NSView *v) {
    if ([v isKindOfClass:WKWebView.class]) return (WKWebView *)v;
    for (NSView *x in v.subviews.reverseObjectEnumerator) { WKWebView *p = page_in(x); if (p) return p; }
    return nil;
}
static WKWebView *page(uint64_t h) { return page_in(window(h).contentView); }
WKWebView *check_page(uint64_t h) { return page(h); }

uint32_t check_mac(void) { return 1; }

// No icon in the Dock and no menu bar of our own while the window is hidden.
void check_quiet(void) { [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory]; }

// AppKit gives keys to the key window of the active app only. This window cannot be seen and takes no mouse, and the user's app stays active.
// So here is what `sendEvent:` does with a key: the views, the menu bar, then the view that has the keys. WebKit sends keys that way too.
static __weak NSWindow *ghost;
static void (*send_event)(id, SEL, NSEvent *);
static int deep, deepest;
static void send_key(NSApplication *app, SEL s, NSEvent *e) {
    if (!ghost || e.window != ghost || e.type != NSEventTypeKeyDown) { send_event(app, s, e); return; }
    if (++deep > deepest) deepest = deep;
    if (deep > 20) { fprintf(stderr, "a key goes round without end\n"); exit(3); }
    bool command = e.modifierFlags & NSEventModifierFlagCommand;
    if (!(command && ([ghost performKeyEquivalent:e] || [app.mainMenu performKeyEquivalent:e]))) [ghost.firstResponder keyDown:e];
    deep--;
}
static NSWindow *key_window(id app, SEL s) { return ghost; }
static BOOL is_key(id w, SEL s) { return w == ghost; }
void check_ghost(uint64_t h) {
    ghost = window(h);
    ghost.alphaValue = 0; ghost.ignoresMouseEvents = YES;
    [ghost orderBack:nil];
    method_setImplementation(class_getInstanceMethod(NSApplication.class, @selector(keyWindow)), (IMP)key_window);
    method_setImplementation(class_getInstanceMethod(NSWindow.class, @selector(isKeyWindow)), (IMP)is_key);
    send_event = (void (*)(id, SEL, NSEvent *))method_setImplementation(class_getInstanceMethod(NSApplication.class, @selector(sendEvent:)), (IMP)send_key);
}

// The key C of the layout "Dvorak - QWERTY Command" gives j, and c with Command. Would the app get it as a shortcut?
extern bool wf_app_shortcut(NSEvent *e, uint32_t *letter);
@interface CKKey : NSEvent
@property (nonatomic) NSString *with_command;
@end
@implementation CKKey
- (NSEventModifierFlags)modifierFlags { return NSEventModifierFlagCommand; }
- (NSString *)charactersIgnoringModifiers { return @"j"; }
- (NSString *)charactersByApplyingModifiers:(NSEventModifierFlags)f { return f & NSEventModifierFlagCommand ? self.with_command : @"j"; }
@end
uint32_t check_dvorak(uint32_t command) { @autoreleasepool {
    CKKey *k = [CKKey new]; uint32_t letter = 0;
    k.with_command = [NSString stringWithFormat:@"%C", (unichar)command];
    return wf_app_shortcut(k, &letter) ? letter : 0;
} }

// How often one key was sent again while it was handled. 1 or 2 is right.
uint32_t check_deepest(void) { return (uint32_t)deepest; }

void check_front(uint64_t h) {
    NSWindow *w = window(h);
    w.level = NSFloatingWindowLevel;
    [NSApp activateIgnoringOtherApps:YES];
    [w makeKeyAndOrderFront:nil];
}

uint32_t check_focus(uint64_t h) { WKWebView *p = page(h); return p && [window(h) makeFirstResponder:p]; }
uint32_t check_focused(uint64_t h) { return window(h).firstResponder == page(h); }
uint32_t check_visible(uint64_t h) { return window(h).isVisible && window(h).isKeyWindow; }

uint32_t check_kill(uint64_t h) {
    pid_t p = [[page(h) valueForKey:@"_webProcessIdentifier"] intValue];
    return p > 0 && !kill(p, SIGKILL);
}
uint32_t check_process(uint64_t h) { return page(h) ? [[page(h) valueForKey:@"_webProcessIdentifier"] unsignedIntValue] : 0; }
uint32_t check_alive(uint32_t pid) { return pid && !kill((pid_t)pid, 0); }

// The place of the first page in the window, from the top left: x, y, w, h.
float check_where(uint64_t h, uint32_t what) {
    NSView *box = page(h).superview, *root = window(h).contentView;
    NSRect r = [box convertRect:box.bounds toView:nil];
    double all[4] = { r.origin.x, NSHeight(root.frame) - NSMaxY(r), r.size.width, r.size.height };
    return (float)all[what & 3];
}

// `ui` asks the keyboard layout of this Mac for the letter of a key, also of a made one. In Russian that is another one, so here each key keeps its own.
static NSString *own_letter(NSEvent *e, SEL s, NSEventModifierFlags f) { return e.characters; }
void check_key(uint64_t h, uint32_t letter, uint32_t code, uint32_t command) {
    method_setImplementation(class_getInstanceMethod(NSEvent.class, @selector(charactersByApplyingModifiers:)), (IMP)own_letter);
    NSString *s = [NSString stringWithFormat:@"%C", (unichar)letter];
    NSEventModifierFlags f = (command & 1 ? NSEventModifierFlagCommand : 0) | (command & 2 ? NSEventModifierFlagShift : 0);
    for (int up = 0; up < 2; up++)
        [NSApp postEvent:[NSEvent keyEventWithType:up ? NSEventTypeKeyUp : NSEventTypeKeyDown location:NSZeroPoint modifierFlags:f timestamp:CACurrentMediaTime() windowNumber:window(h).windowNumber context:nil characters:s charactersIgnoringModifiers:s isARepeat:NO keyCode:(unsigned short)code] atStart:NO];
}

// kind: 0 down, 1 moved with the button held, 2 up.
void check_mouse(uint64_t h, float x, float y, uint32_t kind) {
    NSEventType t = kind == 0 ? NSEventTypeLeftMouseDown : kind == 1 ? NSEventTypeLeftMouseDragged : NSEventTypeLeftMouseUp;
    [NSApp postEvent:[NSEvent mouseEventWithType:t location:NSMakePoint(x, NSHeight(window(h).contentView.frame) - y) modifierFlags:0 timestamp:CACurrentMediaTime() windowNumber:window(h).windowNumber context:nil eventNumber:0 clickCount:1 pressure:kind == 2 ? 0 : 1] atStart:NO];
}

// phase: 1 begins, 2 goes on, 4 ends.
void check_wheel(uint64_t h, float x, float y, int32_t right, int32_t down, uint32_t phase) {
    void (*place)(CGEventRef, CGPoint) = (void (*)(CGEventRef, CGPoint))dlsym(RTLD_DEFAULT, "CGEventSetWindowLocation");
    CGEventRef c = CGEventCreateScrollWheelEvent(NULL, kCGScrollEventUnitPixel, 2, -down, -right);
    CGEventSetIntegerValueField(c, kCGScrollWheelEventIsContinuous, 1);
    CGEventSetIntegerValueField(c, kCGScrollWheelEventScrollPhase, phase);
    CGEventSetIntegerValueField(c, 51, window(h).windowNumber);
    if (place) place(c, CGPointMake(x, y));
    [NSApp postEvent:[NSEvent eventWithCGEvent:c] atStart:NO];
    CFRelease(c);
}

static NSBitmapImageRep *on_screen(uint64_t h) {
    typedef CGImageRef (*Take)(CGRect, uint32_t, uint32_t, uint32_t);
    Take take = (Take)dlsym(RTLD_DEFAULT, "CGWindowListCreateImage");
    CGImageRef i = take ? take(CGRectNull, 1u << 3, (uint32_t)window(h).windowNumber, 1u | 1u << 3) : NULL;
    if (!i) return nil;
    NSBitmapImageRep *r = [[NSBitmapImageRep alloc] initWithCGImage:i];
    CGImageRelease(i);
    return r;
}
uint32_t check_color(uint64_t h, float x, float y) { @autoreleasepool {
    NSBitmapImageRep *r = on_screen(h); NSWindow *w = window(h);
    double scale = r.pixelsWide / NSWidth(w.frame), bar = NSHeight(w.frame) - NSHeight(w.contentView.frame);
    NSColor *c = [[r colorAtX:(NSInteger)(x * scale) y:(NSInteger)((y + bar) * scale)] colorUsingColorSpace:NSColorSpace.sRGBColorSpace];
    return c ? (uint32_t)lround(c.redComponent * 255) << 16 | (uint32_t)lround(c.greenComponent * 255) << 8 | (uint32_t)lround(c.blueComponent * 255) : 0;
} }
uint32_t check_picture(uint64_t h, const uint8_t *path, size_t len) {
    NSData *png = [on_screen(h) representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
    return [png writeToFile:[[NSString alloc] initWithBytes:path length:len encoding:NSUTF8StringEncoding] atomically:YES];
}

// A pass of the app itself, beside that of the widgets. The weak one stands in for a library that has no such call.
typedef void (*Pass)(void *, void *, void *, void *, uint32_t, uint32_t, float);
extern void blood_mac_set_post_pass(uint64_t host, Pass pass, void *ctx);
__attribute__((weak)) void webferatu_set_post_pass(uint64_t h, Pass pass, void *ctx) { blood_mac_set_post_pass(h, pass, ctx); }
static uint32_t passes;
static void pass(void *ctx, void *device, void *commands, void *target, uint32_t w, uint32_t h, float scale) { if (ctx == &passes && target) passes++; }
void check_pass(uint64_t h) { webferatu_set_post_pass(h, pass, &passes); }
uint32_t check_passes(void) { uint32_t n = passes; passes = 0; return n; }

// Scroll bars that take room, as with a mouse. For this program only.
void check_wide_scroll_bars(void) { [NSUserDefaults.standardUserDefaults setVolatileDomain:@{ @"AppleShowScrollBars": @"Always" } forName:NSArgumentDomain]; }

// The clipboard belongs to the person: this program gets one of its own, before anything reads or writes one.
static NSPasteboard *own;
static NSPasteboard *(*by_name)(id, SEL, NSPasteboardName);
static NSPasteboard *general(id k, SEL s) { return own; }
static NSPasteboard *named(id k, SEL s, NSPasteboardName name) { return [name isEqual:NSPasteboardNameGeneral] ? own : by_name(k, s, name); }
void check_own_clipboard(void) { @autoreleasepool {
    own = [NSPasteboard pasteboardWithUniqueName];
    if (by_name) return;
    by_name = (NSPasteboard *(*)(id, SEL, NSPasteboardName))method_setImplementation(class_getClassMethod(NSPasteboard.class, @selector(pasteboardWithName:)), (IMP)named);
    method_setImplementation(class_getClassMethod(NSPasteboard.class, @selector(generalPasteboard)), (IMP)general);
} }
uint32_t check_copied(uint8_t *out, size_t len) { @autoreleasepool {
    NSData *d = [[own stringForType:NSPasteboardTypeString] ?: @"nothing" dataUsingEncoding:NSUTF8StringEncoding];
    [d getBytes:out length:MIN(d.length, len)];
    return (uint32_t)MIN(d.length, len);
} }
