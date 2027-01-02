// What an input method does with a page: it marks a word, takes it back or puts it in, and asks where the caret is.
#import <AppKit/AppKit.h>
#import <WebKit/WebKit.h>
#include <objc/runtime.h>
#include <stdint.h>
WKWebView *check_page(uint64_t h);
@interface WKWebView (Typing) <NSTextInputClient>
- (void)firstRectForCharacterRange:(NSRange)r completionHandler:(void (^)(NSRect, NSRange))then;
- (void)selectedRangeWithCompletionHandler:(void (^)(NSRange))then;
@end
static NSString *text(const uint8_t *s, size_t len) { return [[NSString alloc] initWithBytes:s length:len encoding:NSUTF8StringEncoding]; }
static bool open_word;
void check_mark(uint64_t h, const uint8_t *s, size_t len) { @autoreleasepool {
    NSString *t = text(s, len); open_word = len > 0;
    [check_page(h) setMarkedText:t selectedRange:NSMakeRange(t.length, 0) replacementRange:NSMakeRange(NSNotFound, 0)];
} }
void check_insert(uint64_t h, const uint8_t *s, size_t len) { @autoreleasepool { open_word = false; [check_page(h) insertText:text(s, len) replacementRange:NSMakeRange(NSNotFound, 0)]; } }

// From now on there is an input method that takes Escape while a word is open, as the real ones do.
static IMP real;
static void by_method(NSTextInputContext *k, SEL s, NSEvent *e, void (^then)(BOOL)) {
    if (e.type != NSEventTypeKeyDown || e.keyCode != 53 || !open_word) { ((void (*)(id, SEL, NSEvent *, void (^)(BOOL)))real)(k, s, e, then); return; }
    [(WKWebView *)k.client setMarkedText:@"" selectedRange:NSMakeRange(0, 0) replacementRange:NSMakeRange(NSNotFound, 0)];
    open_word = false; then(YES);
}
uint32_t check_method(void) {
    Method m = class_getInstanceMethod(NSTextInputContext.class, NSSelectorFromString(@"handleEventByInputMethod:completionHandler:"));
    if (m && !real) real = method_setImplementation(m, (IMP)by_method);
    return m != nil;
}

// Where the window of the input method goes, in the page: x, y from the top left, height. -1 until WebKit has answered the last `ask`.
static NSRect caret; static bool there;
void check_ask_caret(uint64_t h) { @autoreleasepool {
    WKWebView *p = check_page(h); there = false;
    [p selectedRangeWithCompletionHandler:^(NSRange at) {
        [p firstRectForCharacterRange:at completionHandler:^(NSRect r, NSRange real) { caret = [p convertRect:[p.window convertRectFromScreen:r] fromView:nil]; if (!p.isFlipped) caret.origin.y = NSHeight(p.bounds) - NSMaxY(caret); there = true; }];
    }];
} }
float check_caret(uint32_t what) { return !there ? -1 : (float)(what == 0 ? caret.origin.x : what == 1 ? caret.origin.y : caret.size.height); }
