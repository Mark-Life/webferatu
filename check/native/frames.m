// What the widgets rely on inside `ui`, seen from a pass over each frame and from an imitated drag. No visible window.
#import <AppKit/AppKit.h>
#import <Metal/Metal.h>
#include <stdint.h>

extern void *blood_mac_nswindow(uint64_t host);
extern float check_where(uint64_t h, uint32_t what);
extern void webferatu_set_post_pass(uint64_t h, void (*pass)(void *, void *, void *, void *, uint32_t, uint32_t, float), void *ctx);

static uint64_t host;
static uint32_t frames, shown_before; static float stood;
static float during; static uint32_t folded;

static NSView *blood(void) {
    for (NSView *v in ((__bridge NSWindow *)blood_mac_nswindow(host)).contentView.subviews) if ([v.className isEqual:@"UiMetalView"]) return v;
    return nil;
}
static void look(void *ctx, void *device, void *commands, void *target, uint32_t w, uint32_t h, float scale) {
    frames++;
    if (((__bridge id<MTLCommandBuffer>)commands).status >= MTLCommandBufferStatusCommitted) shown_before++;
    stood = check_where(host, 1);
}
void check_look(uint64_t h) { host = h; frames = 0; shown_before = 0; webferatu_set_post_pass(h, look, NULL); }
uint32_t check_frames(void) { return frames; }
uint32_t check_shown_before(void) { return shown_before; }
// Where the widget stood when `ui` had drawn its last frame, before the widgets were placed.
float check_stood(void) { return stood; }

// The window gets smaller inside one wait for input, as in a drag of its edge.
void check_fold(uint64_t h, float narrower, float lower) {
    host = h; folded = 0;
    dispatch_async(dispatch_get_main_queue(), ^{
        NSWindow *w = (__bridge NSWindow *)blood_mac_nswindow(host); NSNotificationCenter *c = NSNotificationCenter.defaultCenter;
        [c postNotificationName:NSWindowWillStartLiveResizeNotification object:w];
        [blood() viewWillStartLiveResize];
        for (int i = 1; i <= 5; i++) {
            NSRect f = w.frame;
            [w setFrame:NSMakeRect(f.origin.x, f.origin.y + lower / 5, f.size.width - narrower / 5, f.size.height - lower / 5) display:YES];
        }
        during = check_where(host, 1); folded = 1 + (uint32_t)check_where(host, 2);
        [blood() viewDidEndLiveResize];
        [c postNotificationName:NSWindowDidEndLiveResizeNotification object:w];
    });
}
uint32_t check_folded(void) { return folded; }
float check_during(void) { return during; }
