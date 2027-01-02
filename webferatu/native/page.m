// The page: its scripts, its keys and its menu.
#include "widget.h"
#import <QuartzCore/QuartzCore.h>
#include <objc/runtime.h>

static NSString *const SIZE_JS = @WF_SIZE_JS;
static NSString *const PAGE_JS = @WF_PAGE_JS;
// A mouse and keys are seen in `WFPage`. This hears a press or a change by VoiceOver, a menu or a pinch. A `click` of a script is not trusted, but a text that it puts in with `execCommand` is: such a page stays for nothing.
static NSString *const USED_JS = @WF_USED_JS;

// Held here: WebKit ends a world that nobody holds, and all names of elements with it.
WKContentWorld *wf_world(void) { static WKContentWorld *all; if (!all) all = [WKContentWorld worldWithName:@"webferatu"]; return all; }

// For each pool WebKit reads the list of all fonts before its first process: 20 ms of the main thread and more. A page still has a process, a store and a proxy of its own.
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
static WKProcessPool *pool(void) { static WKProcessPool *all; if (!all) all = [WKProcessPool new]; return all; }
#pragma clang diagnostic pop

// A service worker belongs to no page, so for its keys WebKit asks the store. Since macOS 15: before that it goes to the keychain.
@interface WFKeys : NSObject
@property (nonatomic) NSData *key;
@end
@implementation WFKeys
- (void)webCryptoMasterKey:(void (^)(NSData *))answer { answer(self.key); }
@end
void wf_keep_keys(WKWebsiteDataStore *s, NSData *key) {
    static char place; WFKeys *k = [WFKeys new]; k.key = key;
    if (![s respondsToSelector:NSSelectorFromString(@"set_delegate:")]) return;
    objc_setAssociatedObject(s, &place, k, OBJC_ASSOCIATION_RETAIN);
    [s setValue:k forKey:@"_delegate"];
}

WKWebViewConfiguration *wf_configuration(WFSlot *slot) {
    WKWebViewConfiguration *c = [WKWebViewConfiguration new];
    c.processPool = pool();
    c.websiteDataStore = WKWebsiteDataStore.nonPersistentDataStore;
    wf_keep_keys(c.websiteDataStore, slot.secret);
    c.preferences.tabFocusesLinks = YES;
    c.preferences.javaScriptCanOpenWindowsAutomatically = NO;
    c.allowsAirPlayForMediaPlayback = NO;
    c.mediaTypesRequiringUserActionForPlayback = WKAudiovisualMediaTypeAll;
    WKUserContentController *all = c.userContentController;
    [all addScriptMessageHandler:(id<WKScriptMessageHandler>)slot contentWorld:wf_world() name:@"size"];
    [all addScriptMessageHandler:(id<WKScriptMessageHandler>)slot contentWorld:wf_world() name:@"select"];
    [all addScriptMessageHandler:(id<WKScriptMessageHandler>)slot contentWorld:wf_world() name:@"used"];
    [all addScriptMessageHandler:(id<WKScriptMessageHandler>)slot contentWorld:WKContentWorld.pageWorld name:@"webferatu"];
    [all addUserScript:[[WKUserScript alloc] initWithSource:SIZE_JS injectionTime:WKUserScriptInjectionTimeAtDocumentStart forMainFrameOnly:YES inContentWorld:wf_world()]];
    [all addUserScript:[[WKUserScript alloc] initWithSource:PAGE_JS injectionTime:WKUserScriptInjectionTimeAtDocumentStart forMainFrameOnly:YES inContentWorld:WKContentWorld.pageWorld]];
    [all addUserScript:[[WKUserScript alloc] initWithSource:WF_SELECT_JS injectionTime:WKUserScriptInjectionTimeAtDocumentStart forMainFrameOnly:NO inContentWorld:wf_world()]];
    [all addUserScript:[[WKUserScript alloc] initWithSource:USED_JS injectionTime:WKUserScriptInjectionTimeAtDocumentStart forMainFrameOnly:YES inContentWorld:wf_world()]];
    if (slot.room) [all addUserScript:[[WKUserScript alloc] initWithSource:WF_NO_CURSOR injectionTime:WKUserScriptInjectionTimeAtDocumentStart forMainFrameOnly:NO inContentWorld:wf_world()]];
    return c;
}

// Command with a letter, digit or sign belongs to the app. Undo, redo, cut, copy, paste, select all and the keys that move in a text stay here.
bool wf_app_shortcut(NSEvent *e, uint32_t *letter) {
    if (!(e.modifierFlags & NSEventModifierFlagCommand)) return false;
    // Some keyboards have other letters with Command: Latin ones, or those of QWERTY.
    NSString *s = [e charactersByApplyingModifiers:NSEventModifierFlagCommand];
    if (!s.length || [s characterAtIndex:0] <= ' ') s = [e charactersByApplyingModifiers:0];
    if (!s.length) s = e.charactersIgnoringModifiers;
    if (!s.length) return false;
    unichar c = [s characterAtIndex:0];
    if (c >= 'A' && c <= 'Z') c += 32;
    if (c <= ' ' || c > 126) return false;
    bool other = e.modifierFlags & (NSEventModifierFlagOption | NSEventModifierFlagControl);
    if (!other && strchr("zxcva", c)) return false;
    *letter = c;
    return true;
}

// A web view takes text from the keyboard and from input methods, but its header does not say so.
@interface WKWebView (Text) <NSTextInputClient> @end

@implementation WFPage
- (void)touch { self.slot.touched = CACurrentMediaTime(); self.slot.answered = 0; [self.slot used_by_person]; [self.slot watch]; }
// It is asked before the page and before the menu bar. NO sends the key on: to the menu bar, then to `keyDown:`.
// Nothing here may send an event to the window or the app again: WebKit does that itself for each key the page left, and it would never end.
- (BOOL)performKeyEquivalent:(NSEvent *)e {
    uint32_t letter;
    if (self.window.firstResponder != self || wf_app_shortcut(e, &letter)) return NO;
    [self touch];
    return [self.slot hold_command:e] || [super performKeyEquivalent:e];
}
- (void)keyDown:(NSEvent *)e {
    [self touch];
    // The input method takes its word back with Escape, or goes back a step and marks the word anew. A page can end the word itself, and nobody tells: so one Escape for each step.
    bool word = self.composing && e.keyCode == 53;
    if (word) self.composing = false;
    if (word || (![self.slot gives_back:e] && ![self.slot hold:e])) [super keyDown:e];
}
- (void)setMarkedText:(id)s selectedRange:(NSRange)at replacementRange:(NSRange)in { self.composing = [s length] > 0; [super setMarkedText:s selectedRange:at replacementRange:in]; }
- (void)insertText:(id)s replacementRange:(NSRange)in { self.composing = false; [super insertText:s replacementRange:in]; }
- (void)unmarkText { self.composing = false; [super unmarkText]; }
- (BOOL)resignFirstResponder { self.composing = false; BOOL yes = [super resignFirstResponder]; if (yes) wf_keeps_keys(self, YES); return yes; }
- (void)keyUp:(NSEvent *)e { if (![self.slot hold:e]) [super keyUp:e]; }
- (void)mouseDown:(NSEvent *)e { self.slot.pressed = true; [self touch]; if (![self.slot hold:e]) [super mouseDown:e]; }
- (void)mouseDragged:(NSEvent *)e { if (![self.slot hold:e]) [super mouseDragged:e]; }
- (void)mouseUp:(NSEvent *)e { self.slot.pressed = false; [self touch]; if (![self.slot hold:e]) [super mouseUp:e]; }
// What waited.
- (void)take:(NSEvent *)e {
    if (e.type == NSEventTypeLeftMouseDown) [self mouseDown:e];
    else if (e.type == NSEventTypeLeftMouseUp) [self mouseUp:e];
    else if (e.type == NSEventTypeLeftMouseDragged) [self mouseDragged:e];
    else if (e.type == NSEventTypeKeyUp) [self keyUp:e];
    else if (!(e.modifierFlags & NSEventModifierFlagCommand) || ![self performKeyEquivalent:e]) [self keyDown:e];
}
// A click that waited would take the keys back from where the person is by now.
- (BOOL)becomeFirstResponder {
    if (!self.slot.passing) { BOOL yes = [super becomeFirstResponder]; if (yes) wf_keeps_keys(self, NO); return yes; }
    NSWindow *w = self.window; NSResponder *other = self.slot.other;
    dispatch_async(dispatch_get_main_queue(), ^{ if (w.firstResponder == w) [w makeFirstResponder:other]; });
    return NO;
}
- (void)rightMouseDown:(NSEvent *)e { [self touch]; [super rightMouseDown:e]; }
- (void)otherMouseDown:(NSEvent *)e { [self touch]; [super otherMouseDown:e]; }
- (void)magnifyWithEvent:(NSEvent *)e { [self touch]; [super magnifyWithEvent:e]; }
- (void)rotateWithEvent:(NSEvent *)e { [self touch]; [super rotateWithEvent:e]; }
- (void)selectAll:(id)sender { [self touch]; [super selectAll:sender]; }
- (void)willOpenMenu:(NSMenu *)menu withEvent:(NSEvent *)e {
    [super willOpenMenu:menu withEvent:e];
    [self touch];
    for (NSMenuItem *i in menu.itemArray.copy)
        if ([@[@"WKMenuItemIdentifierReload", @"WKMenuItemIdentifierOpenLinkInNewWindow", @"WKMenuItemIdentifierOpenImageInNewWindow", @"WKMenuItemIdentifierOpenFrameInNewWindow", @"WKMenuItemIdentifierOpenMediaInNewWindow", @"WKMenuItemIdentifierDownloadImage", @"WKMenuItemIdentifierDownloadLinkedFile", @"WKMenuItemIdentifierDownloadMedia"] containsObject:i.identifier]) [menu removeItem:i];
}
// A file that is dropped on a page can be read by it.
- (NSDragOperation)draggingEntered:(id<NSDraggingInfo>)d { return NSDragOperationNone; }
- (NSDragOperation)draggingUpdated:(id<NSDraggingInfo>)d { return NSDragOperationNone; }
- (BOOL)performDragOperation:(id<NSDraggingInfo>)d { return NO; }
@end
