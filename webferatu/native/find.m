// The person looks for words in a page. WebKit tells only if there are any.
#include "hands.h"

enum { FOUND_NO = 0, FOUND_YES, FOUND_NOTHING_SAID };
static const double ANSWERS = 5;

void wf_find_words(WFPlace *place, uint32_t ticket, NSString *words, bool back) {
    if (![place isKindOfClass:WFPanel.class]) return;
    WFPanel *s = (WFPanel *)place; WKWebView *p = s.page;
    __block bool told = false;
    void (^tell)(int, NSString *) = ^(int how, NSString *why) { if (!told) wf_note(s, FOUND, ticket, how, 0, 0, why); told = true; };
    if (s.trouble || p.hidden || s.hung || s.stands_still || !p.backForwardList.currentItem) { tell(FOUND_NOTHING_SAID, s.stands_still ? @"the page waits for an answer to its question" : @"there is no page"); return; }
    in_s(ANSWERS, ^{ tell(FOUND_NOTHING_SAID, @"the page does not answer"); });
    if (!words.length) { wf_ask(p, nil, @"getSelection().removeAllRanges()", @{}, wf_world(), ^(id r) { tell(FOUND_NO, nil); }); return; }
    WKFindConfiguration *c = [WKFindConfiguration new];
    c.backwards = back;
    [p findString:words withConfiguration:c completionHandler:^(WKFindResult *r) { tell(r.matchFound ? FOUND_YES : FOUND_NO, nil); }];
}
