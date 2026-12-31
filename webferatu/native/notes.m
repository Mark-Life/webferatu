// What the widgets tell, until Blood reads it.
#include "widget.h"

@interface WFNote : NSObject
@property (nonatomic) uint64_t window;
@property (nonatomic) Head head;
@property (nonatomic, weak) WFSlot *slot;
@property (nonatomic) NSData *text;
@end
@implementation WFNote @end

// A page can talk without end. What Blood has not read by then is lost; heights, answers and stops are not.
enum { MOST = 1000, LONGEST = 1 << 20 };
static NSMutableArray<WFNote *> *notes;

static void wake(void) {
    [NSApp postEvent:[NSEvent otherEventWithType:NSEventTypeApplicationDefined location:NSZeroPoint modifierFlags:0 timestamp:0 windowNumber:0 context:nil subtype:0 data1:0 data2:0] atStart:NO];
}

void wf_note(WFSlot *s, uint32_t kind, double a, double b, double c, NSString *text) {
    if (!notes) notes = [NSMutableArray new];
    bool talk = kind == LINE || kind == MESSAGE || kind == LINK;
    if (talk && s.unread >= MOST) return;
    NSData *bytes = [text ?: @"" dataUsingEncoding:NSUTF8StringEncoding allowLossyConversion:YES];
    if (bytes.length > LONGEST) {
        if (kind == ANSWER) { b = 0; bytes = [@"the answer is longer than 1 MB" dataUsingEncoding:NSUTF8StringEncoding]; }
        else { kind = LINE; bytes = [@"error:webferatu: a text longer than 1 MB was dropped" dataUsingEncoding:NSUTF8StringEncoding]; }
    }
    WFNote *note = [WFNote new];
    note.window = s.window_id; note.slot = s; note.text = bytes;
    note.head = (Head){ s.n, kind, bytes.length, a, b, c };
    s.unread++;
    [notes addObject:note];
    wake();
}

void wf_line(WFSlot *s, NSString *level, NSString *text) { wf_note(s, LINE, 0, 0, 0, [NSString stringWithFormat:@"%@:%@", level, text]); }

void wf_forget(uint64_t window, uint32_t n) {
    [notes filterUsingPredicate:[NSPredicate predicateWithBlock:^BOOL(WFNote *x, id _) { return x.window != window || x.head.n != n; }]];
}

static NSUInteger first(uint64_t window) {
    return notes ? [notes indexOfObjectPassingTest:^BOOL(WFNote *x, NSUInteger i, BOOL *stop) { return x.window == window; }] : NSNotFound;
}

uint32_t webferatu_next(uint64_t window, Head *head) {
    NSUInteger i = first(window);
    if (i == NSNotFound) return 0;
    *head = notes[i].head;
    return 1;
}

void webferatu_text(uint64_t window, uint8_t *out, size_t len) {
    NSUInteger i = first(window);
    if (i == NSNotFound) return;
    [notes[i].text getBytes:out length:len];
    notes[i].slot.unread--;
    [notes removeObjectAtIndex:i];
}
