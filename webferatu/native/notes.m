// What the widgets tell, until Blood reads it.
#include "widget.h"

@interface WFNote : NSObject
@property (nonatomic) uint64_t window;
@property (nonatomic) Head head;
@property (nonatomic, weak) WFPlace *slot;
@property (nonatomic) NSData *text;
@end
@implementation WFNote @end

// A page can talk without end. What Blood has not read by then is lost; heights, answers and stops are not.
enum { MOST = 1000, LONGEST = 1 << 20, HEAVIEST = 4 << 20 };
static NSMutableArray<WFNote *> *notes;

static void wake(void) {
    [NSApp postEvent:[NSEvent otherEventWithType:NSEventTypeApplicationDefined location:NSZeroPoint modifierFlags:0 timestamp:0 windowNumber:0 context:nil subtype:0 data1:0 data2:0] atStart:NO];
}

void wf_wake_in(double seconds) {
    static bool coming;
    if (coming) return;
    coming = true;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(seconds * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{ coming = false; wake(); });
}

// A picture is asked for, so it is no talk of the page.
static uint64_t weight(WFNote *x) { return x.head.kind == PICTURE || x.head.kind == SAW || x.head.kind == PICKED || x.head.kind == DID ? 0 : x.head.len; }

static void put(WFPlace *s, uint32_t kind, double a, double b, double c, double d, NSData *bytes) {
    if (s.gone) return;
    if (!notes) notes = [NSMutableArray new];
    WFNote *note = [WFNote new];
    note.window = s.window_id; note.slot = s; note.text = bytes;
    note.head = (Head){ s.n, kind, bytes.length, a, b, c, d };
    s.unread++; s.heavy += weight(note);
    [notes addObject:note];
    wake();
}

// Of these only the newest counts, so they need no limit.
static void forget_last(WFPlace *s, uint32_t kind) {
    NSUInteger i = [notes indexOfObjectPassingTest:^BOOL(WFNote *x, NSUInteger i, BOOL *stop) { return x.slot == s && x.head.kind == kind; }];
    if (!notes || i == NSNotFound) return;
    s.unread--; s.heavy -= weight(notes[i]);
    [notes removeObjectAtIndex:i];
}

bool wf_too_long(NSString *s) { return [s lengthOfBytesUsingEncoding:NSUTF8StringEncoding] > LONGEST; }

// Said once for each load. It passes the limits itself.
static void drop(WFPlace *s) {
    if (s.dropped) return;
    s.dropped = true;
    put(s, LINE, 0, 0, 0, 0, [@"error:webferatu: the page talks faster than the app reads, so some of it was dropped" dataUsingEncoding:NSUTF8StringEncoding]);
}

void wf_note(WFPlace *s, uint32_t kind, double a, double b, double c, double d, NSString *text) {
    if (kind == SAVED || kind == SELECTED || kind == UNSAVED || kind == PAGE) forget_last(s, kind);
    if (kind == SAVED) forget_last(s, UNSAVED);
    bool talk = kind == LINE || kind == MESSAGE || kind == LINK;
    if (talk && s.unread >= MOST) { drop(s); return; }
    NSData *bytes = [text ?: @"" dataUsingEncoding:NSUTF8StringEncoding allowLossyConversion:YES];
    if (bytes.length > LONGEST) {
        if (kind == ANSWER) { b = 0; bytes = [@"the answer is longer than 1 MB" dataUsingEncoding:NSUTF8StringEncoding]; }
        else { kind = LINE; bytes = [@"error:webferatu: a text longer than 1 MB was dropped" dataUsingEncoding:NSUTF8StringEncoding]; }
    }
    if (talk && s.heavy + bytes.length > HEAVIEST) { drop(s); return; }
    put(s, kind, a, b, c, d, bytes);
}

void wf_line(WFPlace *s, NSString *level, NSString *text) { wf_note(s, LINE, 0, 0, 0, 0, [NSString stringWithFormat:@"%@:%@", level, text]); }

void wf_picture(WFSlot *s, double width, double height, int why, NSData *png) { put(s, PICTURE, width, height, why, 0, png); }

void wf_sight(WFPlace *s, uint32_t kind, double a, double b, double c, double d, NSString *text, NSData *png) {
    NSMutableData *all = [[text stringByReplacingOccurrencesOfString:@"\0" withString:@" "] dataUsingEncoding:NSUTF8StringEncoding allowLossyConversion:YES].mutableCopy ?: [NSMutableData new];
    [all appendBytes:"" length:1];
    if (png) [all appendData:png];
    put(s, kind, a, b, c, d, all);
}

void wf_forget(uint64_t window, uint32_t n) {
    [notes filterUsingPredicate:[NSPredicate predicateWithBlock:^BOOL(WFNote *x, id _) { return x.window != window || x.head.n != n; }]];
}

static NSUInteger first(uint64_t window) {
    return notes ? [notes indexOfObjectPassingTest:^BOOL(WFNote *x, NSUInteger i, BOOL *stop) { return x.window == window; }] : NSNotFound;
}

uint32_t webferatu_next(uint64_t window, Head *head) { @autoreleasepool {
    NSUInteger i = first(window);
    if (i == NSNotFound) return 0;
    *head = notes[i].head;
    return 1;
} }

void webferatu_text(uint64_t window, uint8_t *out, size_t len) { @autoreleasepool {
    NSUInteger i = first(window);
    if (i == NSNotFound) return;
    [notes[i].text getBytes:out length:len];
    notes[i].slot.unread--; notes[i].slot.heavy -= weight(notes[i]);
    [notes removeObjectAtIndex:i];
} }
