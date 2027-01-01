// What a page may ask macOS and the widget, without a question to the person.
#import <AppKit/AppKit.h>
#import <WebKit/WebKit.h>
#include <dlfcn.h>
#include <objc/runtime.h>
#include <stdint.h>

WKWebView *check_page(uint64_t h);

// What a page hears when it asks for the camera, from the place where WebKit asks: 0 nothing, 1 "ask the person", 2 yes, 3 no.
uint32_t check_camera(uint64_t h) {
    WKWebView *p = check_page(h); id<WKUIDelegate> d = p.UIDelegate; __block uint32_t said = 0;
    WKSecurityOrigin *nobody = nil; WKFrameInfo *none = nil;
    if ([d respondsToSelector:@selector(webView:requestMediaCapturePermissionForOrigin:initiatedByFrame:type:decisionHandler:)])
        [d webView:p requestMediaCapturePermissionForOrigin:nobody initiatedByFrame:none type:WKMediaCaptureTypeCameraAndMicrophone decisionHandler:^(WKPermissionDecision x) { said = (uint32_t)x + 1; }];
    return said;
}

// An answer of a server that got past the first guard: may it be shown? For the whole page, or for a frame in it.
@interface CKAnswer : NSObject
@property (nonatomic, getter=isForMainFrame) BOOL forMainFrame;
@end
@implementation CKAnswer
- (BOOL)canShowMIMEType { return YES; }
@end
uint32_t check_second_answer(uint64_t h, uint32_t whole) { @autoreleasepool {
    WKWebView *p = check_page(h); __block uint32_t may = 0;
    CKAnswer *a = [CKAnswer new]; a.forMainFrame = whole;
    [p.navigationDelegate webView:p decidePolicyForNavigationResponse:(WKNavigationResponse *)a decisionHandler:^(WKNavigationResponsePolicy x) { may = x == WKNavigationResponsePolicyAllow; }];
    return may;
} }

// This program then counts as one that may ask for speech, but the question itself is only counted. 0: it cannot be caught, so nothing may be tried.
static uint32_t questions;
static void question(id k, SEL s, id then) { questions++; }
static void access_question(id k, SEL s, id type, id then) { questions++; }
static NSInteger not_asked(id k, SEL s) { return 0; }
static NSInteger not_asked_for(id k, SEL s, id type) { return 0; }
static bool swap(NSString *name, NSString *call, IMP with) {
    Method m = class_getClassMethod(NSClassFromString(name), NSSelectorFromString(call));
    if (m) method_setImplementation(m, with);
    return m;
}
uint32_t check_catch_questions(void) { @autoreleasepool {
    for (NSString *f in @[@"Speech", @"AVFoundation"]) dlopen([NSString stringWithFormat:@"/System/Library/Frameworks/%@.framework/%@", f, f].UTF8String, RTLD_NOW);
    if (!swap(@"SFSpeechRecognizer", @"requestAuthorization:", (IMP)question) || !swap(@"AVCaptureDevice", @"requestAccessForMediaType:completionHandler:", (IMP)access_question)) return 0;
    if (!swap(@"SFSpeechRecognizer", @"authorizationStatus", (IMP)not_asked) || !swap(@"AVCaptureDevice", @"authorizationStatusForMediaType:", (IMP)not_asked_for)) return 0;
    NSMutableDictionary *info = (NSMutableDictionary *)NSBundle.mainBundle.infoDictionary;
    if (![info isKindOfClass:NSMutableDictionary.class]) return 0;
    for (NSString *k in @[@"NSSpeechRecognitionUsageDescription", @"NSMicrophoneUsageDescription", @"NSCameraUsageDescription"]) info[k] = @"check";
    return 1;
} }
uint32_t check_questions(void) { return questions; }

// A WebKit that does not know the names which turn things off.
static id no_features(id k, SEL s) { return @[]; }
uint32_t check_without_names(uint32_t on) {
    static IMP real;
    Method m = class_getClassMethod(WKPreferences.class, NSSelectorFromString(@"_features"));
    if (!m) return 0;
    if (!real) real = method_getImplementation(m);
    method_setImplementation(m, on ? (IMP)no_features : real);
    return 1;
}

// WebKit asks a widget for a key before it takes one from the keychain. Counts that. 0: the widget has no answer. Then this gives one, so the keychain is never used here.
static uint32_t keys_given;
uint32_t check_keys_given(void) { return keys_given; }
uint32_t check_guard_keychain(void) { @autoreleasepool {
    Class slot = NSClassFromString(@"WFSlot"); SEL s = NSSelectorFromString(@"_webCryptoMasterKeyForWebView:completionHandler:");
    typedef void (*Call)(id, SEL, WKWebView *, void (^)(NSData *));
    Method m = class_getInstanceMethod(slot, s); Call real = m ? (Call)method_getImplementation(m) : NULL;
    IMP ours = imp_implementationWithBlock(^(id me, WKWebView *w, void (^then)(NSData *)) {
        if (!real) { then([NSMutableData dataWithLength:16]); return; }
        real(me, s, w, ^(NSData *d) { if (d.length == 16) keys_given++; then(d ?: [NSMutableData dataWithLength:16]); });
    });
    if (m) method_setImplementation(m, ours); else class_addMethod(slot, s, ours, "v@:@@?");
    return m != NULL;
} }
