// An agent presses keys in a page. None of them goes on to the app, its menu bar or macOS.
#include "hands.h"

static NSDictionary<NSString *, NSArray *> *named(void) {
    #define ARROW(c) ([NSString stringWithFormat:@"%C", (unichar)(c)])
    return @{ @"Enter": @[@"\r", @36], @"Tab": @[@"\t", @48], @"Escape": @[@"\x1b", @53], @"Backspace": @[@"\x7f", @51], @"Space": @[@" ", @49], @"Delete": @[ARROW(NSDeleteFunctionKey), @117],
        @"ArrowUp": @[ARROW(NSUpArrowFunctionKey), @126], @"ArrowDown": @[ARROW(NSDownArrowFunctionKey), @125], @"ArrowLeft": @[ARROW(NSLeftArrowFunctionKey), @123], @"ArrowRight": @[ARROW(NSRightArrowFunctionKey), @124],
        @"Home": @[ARROW(NSHomeFunctionKey), @115], @"End": @[ARROW(NSEndFunctionKey), @119], @"PageUp": @[ARROW(NSPageUpFunctionKey), @116], @"PageDown": @[ARROW(NSPageDownFunctionKey), @121] };
}
// By the place on a keyboard.
static NSDictionary<NSString *, NSNumber *> *letters(void) {
    static NSMutableDictionary *all; if (all) return all;
    all = [NSMutableDictionary new];
    NSString *rows = @"asdfhgzxcv\0bqweryt123465=97-80]ou[ip\0lj'k;\\,/nm.";
    for (NSUInteger i = 0; i < rows.length; i++) if ([rows characterAtIndex:i]) all[[rows substringWithRange:NSMakeRange(i, 1)]] = @(i);
    all[@"`"] = @50;
    return all;
}

// `Command+Shift+K`. What is wrong with it, or nil.
static NSString *read_key(WFAct *a) {
    NSDictionary *with = @{ @"Command": @(NSEventModifierFlagCommand), @"Control": @(NSEventModifierFlagControl), @"Option": @(NSEventModifierFlagOption), @"Shift": @(NSEventModifierFlagShift) };
    NSArray<NSString *> *parts = [a.text componentsSeparatedByString:@"+"]; NSString *key = a.key = parts.lastObject;
    NSEventModifierFlags flags = 0; bool wrong = false;
    for (NSUInteger i = 0; i + 1 < parts.count; i++) { NSNumber *f = with[parts[i]]; wrong |= !f || flags & f.unsignedIntegerValue; flags |= f.unsignedIntegerValue; }
    a.with = flags;
    bool letter = letters()[key.lowercaseString] != nil, strong = flags & (NSEventModifierFlagCommand | NSEventModifierFlagControl);
    if (!wrong && flags & NSEventModifierFlagCommand && [@[@"c", @"x", @"v"] containsObject:key.lowercaseString]) return @"copy, cut and paste would use the clipboard of the person: use Type";
    if (!wrong && letter && parts.count > 1 && !strong) return @"this only writes: use Type";
    if (!wrong && (named()[key] || (letter && strong))) return nil;
    return [NSString stringWithFormat:@"keys: %@, also with Command, Control, Option and Shift, as Shift+Tab. Letters, digits and signs only with Command or Control, as Command+K", [[named().allKeys sortedArrayUsingSelector:@selector(compare:)] componentsJoinedByString:@", "]];
}

// WebKit sends a key that the page does not use to the app again, and the menu bar would take it: Quit, Close, Print.
static NSMapTable<NSEvent *, WFAct *> *sent;
static void keep_from_app(void) {
    if (sent) return;
    sent = [NSMapTable mapTableWithKeyOptions:NSPointerFunctionsWeakMemory | NSPointerFunctionsObjectPointerPersonality valueOptions:NSPointerFunctionsStrongMemory];
    [NSEvent addLocalMonitorForEventsMatchingMask:NSEventMaskKeyDown | NSEventMaskKeyUp handler:^NSEvent *(NSEvent *e) {
        WFAct *a = [sent objectForKey:e];
        a.unused = true;
        return a ? nil : e;
    }];
}

@implementation WFHands (Keys)
// A key goes to what has the focus, so that must be no field that opens a menu with it.
- (void)press:(WFAct *)a {
    NSString *wrong = read_key(a);
    if (wrong) { [self end:a how:CANNOT say:wrong]; return; }
    [self frames:^(NSMutableArray *all) { [self focus:a in:all[0] of:all again:a.asked then:^(NSDictionary *r, NSArray *f) {
        if ([self asks:a for:r]) return;
        [self guard:a for:@"" around:f[1] then:^{ [self focus:a in:f of:all again:true then:^(NSDictionary *r, NSArray *f) { if (![self asks:a for:r]) [self press_now:a]; }]; }];
    }]; }];
}
- (void)focus:(WFAct *)a in:(NSArray *)f of:(NSArray *)all again:(bool)again then:(void (^)(NSDictionary *, NSArray *))then {
    if (![self lives:a]) return;
    a.frame = f[0] == NSNull.null ? nil : f[0];
    wf_ask(self.panel.page, a.frame, @(FOCUS_JS), @{ @"from": @0, @"key": [a.key isEqual:@"Space"] ? @" " : a.key, @"again": @(again), @"strayed": @(self.panel.strayed), @"must": a.must ?: NSNull.null }, wf_world(), ^(NSDictionary *r) {
        if (![self lives:a]) return;
        if (!r || r[@"why"]) { [self end:a how:r ? [r[@"why"] intValue] : NOT_READY say:r ? r[@"say"] : @"the page does not answer"]; return; }
        if (!r[@"inner"]) { [self numbers:r of:a]; then(r, f); return; }
        for (NSArray *g in all) {
            NSArray *way = [g[1] firstObject];
            if (way && way[0] == f[0] && [way[1] isEqual:r[@"inner"]] && [way[2] isEqual:r[@"count"]]) { [self focus:a in:g of:all again:again then:then]; return; }
        }
        [self end:a how:CANNOT say:@"the frame that has the focus cannot be found"];
    });
}
- (void)press_now:(WFAct *)a {
    WFBrowser *p = (WFBrowser *)self.panel.page;
    bool shift = a.with & NSEventModifierFlagShift, letter = a.key.length == 1;
    NSArray *k = letter ? @[shift ? a.key.uppercaseString : a.key.lowercaseString, letters()[a.key.lowercaseString]] : shift && [a.key isEqual:@"Tab"] ? @[@"\x19", @48] : named()[a.key];
    // As a keyboard does it: Control with a letter is another letter.
    unichar c = [a.key.uppercaseString characterAtIndex:0];
    NSString *gives = !letter ? k[0] : a.with & NSEventModifierFlagControl && c >= 'A' && c <= 'Z' ? [NSString stringWithFormat:@"%C", (unichar)(c & 31)] : a.with & NSEventModifierFlagCommand ? a.key.lowercaseString : k[0];
    if (self.panel.strayed) { [self press:a]; return; }
    keep_from_app();
    [self counts]; [self press_begins:a];
    for (NSNumber *t in @[@(NSEventTypeKeyDown), @(NSEventTypeKeyUp)]) {
        NSEvent *e = [NSEvent keyEventWithType:t.unsignedIntegerValue location:NSZeroPoint modifierFlags:a.with timestamp:NSProcessInfo.processInfo.systemUptime windowNumber:0 context:nil characters:gives charactersIgnoringModifiers:k[0] isARepeat:NO keyCode:[k[1] unsignedShortValue]];
        [sent setObject:a forKey:e];
        [p agent:e];
    }
    [self settle:a];
}
- (bool)key:(WFAct *)a heard:(bool)heard since:(double)since {
    if (!(a.with & NSEventModifierFlagCommand)) { a.unused = false; return false; }
    if (!heard && !a.unused) {
        if (CACurrentMediaTime() - since < AT_MOST) in_s(EVERY, ^{ [self settle:a since:since]; }); else [self end:a how:CANNOT say:@"the page did not get this key"];
        return true;
    }
    // In other apps the menu bar does this one.
    if (!a.unused || a.with != NSEventModifierFlagCommand || ![a.key.lowercaseString isEqual:@"a"]) return false;
    a.unused = false; a.with = 0;
    [self.panel.page selectAll:nil];
    [self settle:a];
    return true;
}
@end
