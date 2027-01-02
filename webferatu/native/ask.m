// What a page asks: dialogs, files, places to save, sign-ins, certificates, camera and place. The app answers. Without an answer it is no, and macOS shows nothing.
#include "panel.h"
#include <Security/Security.h>
#include <objc/runtime.h>
#include <fcntl.h>
#include <sys/stat.h>

enum { ALERT = 0, CONFIRM, PROMPT, LEAVE, FILES, SAVE, SIGN_IN, CERTIFICATE, CAPTURE, PLACE };
enum { SAY_NO = 0, SAY_YES, SAY_TEXT, SAY_PATHS, SAY_LOGIN, SAY_ENOUGH };
enum { RUNS = 0, DONE, FAILED, CUT_OFF };
enum { AT_ONCE = 8, LETTERS = 10000 };
static const double TELLS_EVERY = 0.25, MAKES_IT = 0.05, LOOKS_AGAIN = 5;
// Seconds until nobody answers any more.
double wf_patience = 300;
static uint32_t numbers;

typedef void (^Then)(int how, NSArray<NSString *> *with);
@interface WFAsked : NSObject
@property (nonatomic) int kind;
@property (nonatomic, copy) Then then;
@end
@implementation WFAsked @end

static NSString *origin(WKFrameInfo *f) {
    WKSecurityOrigin *o = f.securityOrigin;
    return !o.host.length ? @"" : o.port ? [NSString stringWithFormat:@"%@://%@:%ld", o.protocol, o.host, (long)o.port] : [NSString stringWithFormat:@"%@://%@", o.protocol, o.host];
}
static NSString *site(NSURL *u) { return !u.host ? @"" : u.port ? [NSString stringWithFormat:@"%@://%@:%@", u.scheme, u.host, u.port] : [NSString stringWithFormat:@"%@://%@", u.scheme, u.host]; }
// A frame in a sandbox has no name of its own, so the page around it stands for it.
static NSString *who(WFPanel *s, WKFrameInfo *f) {
    // `page.URL` is already the next address while it loads. Only a file that comes before any page has no other.
    NSURL *stands = s.page.backForwardList.currentItem.URL;
    NSString *own = f ? origin(f) : @"", *page = site(stands || f ? stands : s.page.URL);
    return own.length || !page.length ? own : !f || f.mainFrame ? page : [@"a frame in " stringByAppendingString:page];
}
// Signs that cannot be seen can turn the letters around and so hide what a file is. A folder takes names of 255 bytes.
static NSString *file_name(NSString *s) {
    s = [[s.lastPathComponent componentsSeparatedByCharactersInSet:NSCharacterSet.controlCharacterSet] componentsJoinedByString:@""];
    while ([s hasPrefix:@"."]) s = [s substringFromIndex:1];
    NSString *end = s.pathExtension.length && s.pathExtension.length < 20 ? [@"." stringByAppendingString:s.pathExtension] : @"", *start = [s substringToIndex:s.length - end.length];
    while (start.length && strlen(start.UTF8String ?: "") + strlen(end.UTF8String ?: "") > 255) start = [start substringToIndex:[start rangeOfComposedCharacterSequenceAtIndex:start.length - 1].location];
    return start.length ? [start stringByAppendingString:end] : @"download";
}
static NSString *cut(NSString *s) {
    if (s.length > LETTERS) s = [[s substringToIndex:[s rangeOfComposedCharacterSequenceAtIndex:LETTERS].location] stringByAppendingString:@"..."];
    return [s stringByReplacingOccurrencesOfString:@"\x1f" withString:@" "] ?: @"";
}

@implementation WFPanel (Asks)
- (void)ask:(int)kind flags:(uint32_t)flags size:(double)size words:(NSArray<NSString *> *)words then:(Then)then {
    bool box = kind <= PROMPT, no = self.gone || self.dead || !self.page || self.muted || (box && (self.quiet || self.page.hidden));
    if (!no && self.questions.count >= AT_ONCE) { no = true; wf_line(self, @"warn", @"webferatu: too many questions at once, so this one got a no"); }
    // Who wants no more questions can still leave.
    if (no) { then(kind == LEAVE ? SAY_YES : SAY_NO, nil); return; }
    WFAsked *q = [WFAsked new]; q.kind = kind; q.then = then;
    NSNumber *n = @(++numbers);
    if (!self.questions) self.questions = [NSMutableDictionary new];
    self.questions[n] = q;
    NSMutableArray *all = [NSMutableArray new];
    for (NSString *w in words) [all addObject:cut(w)];
    wf_note(self, ASKS, n.doubleValue, kind, flags, size, [all componentsJoinedByString:@"\x1f"]);
    __weak WFPanel *me = self;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(wf_patience * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{ [me unask:n]; });
}
- (void)answer:(NSNumber *)n how:(int)how with:(NSArray<NSString *> *)with {
    WFAsked *q = self.questions[n];
    if (!q) return;
    [self.questions removeObjectForKey:n];
    if (how == SAY_ENOUGH) { self.muted = true; how = SAY_NO; }
    // The page stays, so the load that the app asked for is over.
    if (q.kind == LEAVE && how == SAY_NO) { self.quiet = false; self.stays = true; [self changed]; }
    self.answering = n.unsignedIntValue;
    q.then(how, with);
}
- (void)unask:(NSNumber *)n {
    if (!self.questions[n]) return;
    wf_note(self, UNASKED, n.doubleValue, 0, 0, 0, nil);
    [self answer:n how:SAY_NO with:nil];
}
- (void)unask_from:(int)first to:(int)last {
    for (NSNumber *n in [self.questions.allKeys sortedArrayUsingSelector:@selector(compare:)])
        if (self.questions[n].kind >= first && self.questions[n].kind <= last) [self unask:n];
}
- (bool)stands_still {
    for (NSNumber *n in self.questions) if (self.questions[n].kind <= LEAVE) return true;
    return false;
}
// The app sends the page away: what it asked is over, and it may not ask in a dialog again before it goes.
- (void)goes_away:(bool)stops {
    if (self.stands_still && !stops) self.quiet = true;
    [self unask_from:ALERT to:FILES];
    [self unask_from:SIGN_IN to:PLACE];
    if (!stops) [self listens_again];
}
- (void)listens_again { self.muted = false; self.refused = nil; }
- (void)page_began {
    self.quiet = false;
    [self unask_from:ALERT to:FILES];
    [self unask_from:SIGN_IN to:PLACE];
}
- (void)load_failed { [self unask_from:SIGN_IN to:CERTIFICATE]; }
- (void)ends_asking {
    for (NSNumber *n in self.questions.allKeys) [self answer:n how:SAY_NO with:nil];
    for (WFFile *f in self.files.copy) [f stop];
}
// A page that waits for an answer does not answer us, nor do those that share its process.
- (void)hangs {
    bool waits = false;
    for (WFPlace *s in wf_slots(self.window_id)) if ([s isKindOfClass:WFPanel.class] && ((WFPanel *)s).stands_still && wf_share_process(s.page, self.page)) waits = true;
    if (!waits) { [self.pointer stop]; [self ends_acting]; [super hangs]; return; }
    __weak WFPanel *me = self; double since = self.asked;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(LOOKS_AGAIN * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{ WFPanel *s = me; if (s && !s.dead && !s.hung && s.asking && s.asked == since) [s hangs]; });
}

// Dialogs.
- (void)webView:(WKWebView *)w runJavaScriptAlertPanelWithMessage:(NSString *)m initiatedByFrame:(WKFrameInfo *)f completionHandler:(void (^)(void))answer {
    [self ask:ALERT flags:0 size:0 words:@[who(self, f), m] then:^(int how, NSArray *with) { answer(); }];
}
- (void)webView:(WKWebView *)w runJavaScriptConfirmPanelWithMessage:(NSString *)m initiatedByFrame:(WKFrameInfo *)f completionHandler:(void (^)(BOOL))answer {
    [self ask:CONFIRM flags:0 size:0 words:@[who(self, f), m] then:^(int how, NSArray *with) { answer(how == SAY_YES); }];
}
- (void)webView:(WKWebView *)w runJavaScriptTextInputPanelWithPrompt:(NSString *)m defaultText:(NSString *)given initiatedByFrame:(WKFrameInfo *)f completionHandler:(void (^)(NSString *))answer {
    [self ask:PROMPT flags:0 size:0 words:@[who(self, f), m, given ?: @""] then:^(int how, NSArray *with) { answer(how == SAY_TEXT ? with[0] : how == SAY_YES ? given ?: @"" : nil); }];
}
- (void)_webView:(WKWebView *)w runBeforeUnloadConfirmPanelWithMessage:(NSString *)m initiatedByFrame:(WKFrameInfo *)f completionHandler:(void (^)(BOOL))answer {
    [self ask:LEAVE flags:0 size:0 words:@[who(self, f)] then:^(int how, NSArray *with) { if (how != SAY_YES) self.allowed = 0; answer(how == SAY_YES); }];
}

// Files for a page.
- (void)webView:(WKWebView *)w runOpenPanelWithParameters:(WKOpenPanelParameters *)p initiatedByFrame:(WKFrameInfo *)f completionHandler:(void (^)(NSArray<NSURL *> *))answer {
    [self ask:FILES flags:(p.allowsMultipleSelection ? 1 : 0) | (p.allowsDirectories ? 2 : 0) size:0 words:@[who(self, f)] then:^(int how, NSArray<NSString *> *with) {
        NSMutableArray *urls = [NSMutableArray new];
        if (how == SAY_PATHS) for (NSString *path in with) {
            BOOL folder = NO, there = path.absolutePath && [NSFileManager.defaultManager fileExistsAtPath:path isDirectory:&folder];
            if (there && (!folder || p.allowsDirectories)) [urls addObject:[NSURL fileURLWithPath:path isDirectory:folder]];
            else wf_line(self, @"warn", [NSString stringWithFormat:@"webferatu: no such file for the page: %@", path]);
        }
        if (urls.count > 1 && !p.allowsMultipleSelection) [urls removeObjectsInRange:NSMakeRange(1, urls.count - 1)];
        answer(urls.count ? urls : nil);
    }];
}

// A question that many parts of a page have at the same time is asked once. After a no it is not asked again until somebody goes to a page.
- (void)once:(NSString *)key ask:(int)kind flags:(uint32_t)flags words:(NSArray *)words then:(Then)then {
    if ([self.refused containsObject:key]) { then(SAY_NO, nil); return; }
    if (!self.waiting) self.waiting = [NSMutableDictionary new];
    if (self.waiting[key]) { [self.waiting[key] addObject:then]; return; }
    self.waiting[key] = [NSMutableArray arrayWithObject:then];
    [self ask:kind flags:flags size:0 words:words then:^(int how, NSArray *with) {
        NSArray<Then> *all = self.waiting[key];
        [self.waiting removeObjectForKey:key];
        if (how == SAY_NO) { if (!self.refused) self.refused = [NSMutableSet new]; [self.refused addObject:key]; }
        for (Then t in all) t(how, with);
    }];
}
- (void)challenge:(NSURLAuthenticationChallenge *)c then:(void (^)(NSURLSessionAuthChallengeDisposition, NSURLCredential *))answer {
    NSURLProtectionSpace *s = c.protectionSpace; NSString *way = s.authenticationMethod, *host = [NSString stringWithFormat:@"%@:%ld", s.host, (long)s.port];
    if ([way isEqual:NSURLAuthenticationMethodServerTrust]) { [self trust:s.serverTrust of:host then:answer]; return; }
    if (![@[NSURLAuthenticationMethodHTTPBasic, NSURLAuthenticationMethodHTTPDigest, NSURLAuthenticationMethodNTLM, NSURLAuthenticationMethodDefault] containsObject:way]) { answer(NSURLSessionAuthChallengeRejectProtectionSpace, nil); return; }
    uint32_t flags = (c.previousFailureCount ? 1 : 0) | (s.receivesCredentialSecurely ? 2 : 0);
    [self once:[NSString stringWithFormat:@"%@ %@", host, s.realm] ask:SIGN_IN flags:flags words:@[host, s.realm ?: @""] then:^(int how, NSArray *with) {
        if (how == SAY_LOGIN && with.count == 2) answer(NSURLSessionAuthChallengeUseCredential, [NSURLCredential credentialWithUser:with[0] password:with[1] persistence:NSURLCredentialPersistenceForSession]);
        else answer(NSURLSessionAuthChallengeRejectProtectionSpace, nil);
    }];
}
static NSMutableDictionary<NSString *, NSMutableSet *> *named;
// A yes counts for this certificate of this host, in this store, until the program ends.
- (NSMutableSet *)trusted {
    static char key;
    if (!named) named = [NSMutableDictionary new];
    WKWebsiteDataStore *d = self.page.configuration.websiteDataStore;
    NSMutableSet *s = self.store.length ? named[self.store] : d ? objc_getAssociatedObject(d, &key) : nil;
    if (s) return s;
    s = [NSMutableSet new];
    if (self.store.length) named[self.store] = s; else if (d) objc_setAssociatedObject(d, &key, s, OBJC_ASSOCIATION_RETAIN);
    return s;
}
- (void)trust:(SecTrustRef)trust of:(NSString *)host then:(void (^)(NSURLSessionAuthChallengeDisposition, NSURLCredential *))answer {
    NSMutableSet<NSArray *> *good = self.trusted;
    if (!trust) { answer(NSURLSessionAuthChallengePerformDefaultHandling, nil); return; }
    id held = (__bridge id)trust;
    // One server can make this take seconds, and the others do not wait for it.
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
        CFErrorRef e = NULL; bool fine = SecTrustEvaluateWithError((__bridge SecTrustRef)held, &e);
        NSString *why = e ? ((__bridge NSError *)e).localizedDescription : @"";
        if (e) CFRelease(e);
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
        SecCertificateRef first = SecTrustGetCertificateAtIndex((__bridge SecTrustRef)held, 0);
#pragma clang diagnostic pop
        NSData *own = first ? (__bridge_transfer NSData *)SecCertificateCopyData(first) : NSData.data;
        dispatch_async(dispatch_get_main_queue(), ^{
            NSArray *this = @[host, own];
            NSURLCredential *yes = [NSURLCredential credentialForTrust:(__bridge SecTrustRef)held];
            if (fine) { answer(NSURLSessionAuthChallengePerformDefaultHandling, nil); return; }
            if ([good containsObject:this]) { answer(NSURLSessionAuthChallengeUseCredential, yes); return; }
            [self once:[NSString stringWithFormat:@"%@ %lu", host, (unsigned long)own.hash] ask:CERTIFICATE flags:0 words:@[host, why] then:^(int how, NSArray *with) {
                if (how == SAY_YES) { [good addObject:this]; answer(NSURLSessionAuthChallengeUseCredential, yes); }
                else answer(NSURLSessionAuthChallengePerformDefaultHandling, nil);
            }];
        });
    });
}
- (void)webView:(WKWebView *)w didReceiveAuthenticationChallenge:(NSURLAuthenticationChallenge *)c completionHandler:(void (^)(NSURLSessionAuthChallengeDisposition, NSURLCredential *))answer { [self challenge:c then:answer]; }

// After a yes macOS itself asks once, with the words of the app. Without those words it would end the program.
- (bool)has_words:(NSArray<NSString *> *)keys {
    for (NSString *k in keys) if ([NSBundle.mainBundle objectForInfoDictionaryKey:k]) return true;
    wf_line(self, @"warn", [NSString stringWithFormat:@"webferatu: the app said yes, but its Info.plist has no %@, so it is a no", keys[0]]);
    return false;
}
- (void)webView:(WKWebView *)w requestMediaCapturePermissionForOrigin:(WKSecurityOrigin *)o initiatedByFrame:(WKFrameInfo *)f type:(WKMediaCaptureType)t decisionHandler:(void (^)(WKPermissionDecision))answer {
    bool camera = t != WKMediaCaptureTypeMicrophone, sound = t != WKMediaCaptureTypeCamera;
    [self ask:CAPTURE flags:(camera ? 1 : 0) | (sound ? 2 : 0) size:0 words:@[who(self, f)] then:^(int how, NSArray *with) {
        bool yes = how == SAY_YES && (!camera || [self has_words:@[@"NSCameraUsageDescription"]]) && (!sound || [self has_words:@[@"NSMicrophoneUsageDescription"]]);
        answer(yes ? WKPermissionDecisionGrant : WKPermissionDecisionDeny);
    }];
}
- (void)_webView:(WKWebView *)w requestGeolocationPermissionForOrigin:(WKSecurityOrigin *)o initiatedByFrame:(WKFrameInfo *)f decisionHandler:(void (^)(WKPermissionDecision))answer {
    [self ask:PLACE flags:0 size:0 words:@[who(self, f)] then:^(int how, NSArray *with) {
        answer(how == SAY_YES && [self has_words:@[@"NSLocationUsageDescription", @"NSLocationWhenInUseUsageDescription"]] ? WKPermissionDecisionGrant : WKPermissionDecisionDeny);
    }];
}
// Cookies of another site in a frame: still no.
- (void)_webView:(WKWebView *)w requestStorageAccessPanelForDomain:(NSString *)d underCurrentDomain:(NSString *)c completionHandler:(void (^)(BOOL))answer { answer(NO); }
- (void)_webView:(WKWebView *)w requestStorageAccessPanelForDomain:(NSString *)d underCurrentDomain:(NSString *)c forQuirkDomains:(NSDictionary *)q completionHandler:(void (^)(BOOL))answer { answer(NO); }

// Downloads.
- (void)webView:(WKWebView *)w navigationAction:(WKNavigationAction *)a didBecomeDownload:(WKDownload *)d API_AVAILABLE(macos(11.3)) { [self loads_file:d by:who(self, a.sourceFrame)]; }
- (void)webView:(WKWebView *)w navigationResponse:(WKNavigationResponse *)r didBecomeDownload:(WKDownload *)d API_AVAILABLE(macos(11.3)) { [self loads_file:d by:who(self, nil)]; }
- (void)loads_file:(WKDownload *)d by:(NSString *)by API_AVAILABLE(macos(11.3)) {
    WFFile *f = [WFFile new];
    f.panel = self; f.download = d; f.by = by; d.delegate = f;
    if (!self.files) self.files = [NSMutableArray new];
    [self.files addObject:f];
    if (self.gone || self.dead) [f stop];
}
@end

static NSString *const TAKEN_NAME = @"there is already a file with this name";
@implementation WFFile
- (void)tell:(int)state text:(NSString *)text {
    NSProgress *p = ((WKDownload *)self.download).progress;
    if (self.n && self.panel) wf_note(self.panel, FILED, self.n, state, MAX(p.completedUnitCount, 0), MAX(p.totalUnitCount, 0), text);
}
- (void)end:(int)state text:(NSString *)text {
    if (self.over) return;
    self.over = true;
    if (state == DONE) { NSString *wrong = [self put]; if (wrong) { state = FAILED; text = wrong; } }
    if (state != CUT_OFF) [self clean];
    [self tell:state text:text];
    [self.panel.files removeObject:self];
}
// It loads under a name of its own, so nothing that we remove was there before.
- (void)clean { if (self.part) unlink(self.part.fileSystemRepresentation); }
// Only an empty file that we made ourselves is written over.
- (NSString *)put {
    const char *to = self.path.fileSystemRepresentation; int f = open(to, O_CREAT | O_EXCL | O_WRONLY, 0600);
    if (f < 0) return errno == EEXIST ? TAKEN_NAME : @(strerror(errno));
    close(f);
    if (!rename(self.part.fileSystemRepresentation, to)) return nil;
    NSString *why = @(strerror(errno)); unlink(to);
    return why;
}
- (void)stop {
    [self end:CUT_OFF text:nil];
    [self leave:5 / MAKES_IT];
}
// WebKit can make the file after a stop, and would leave it. So it is stopped when the file is there.
- (void)leave:(int)times {
    if (times && self.part && access(self.part.fileSystemRepresentation, F_OK)) {
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(MAKES_IT * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{ [self leave:times - 1]; });
        return;
    }
    [(WKDownload *)self.download cancel:^(NSData *d) { [self clean]; }];
    [self clean];
}
- (void)watch {
    if (self.over) return;
    int64_t now = ((WKDownload *)self.download).progress.completedUnitCount;
    if (now != self.told && self.panel.unread < AT_ONCE) { self.told = now; [self tell:RUNS text:nil]; }
    __weak WFFile *me = self;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(TELLS_EVERY * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{ [me watch]; });
}
- (void)download:(WKDownload *)d decideDestinationUsingResponse:(NSURLResponse *)r suggestedFilename:(NSString *)name completionHandler:(void (^)(NSURL *))answer API_AVAILABLE(macos(11.3)) {
    WFPanel *s = self.panel; NSURL *u = r.URL;
    if (!s || self.over) { answer(nil); return; }
    // The name comes from the server.
    NSString *from = u.host ? site(u) : self.by;
    [s ask:SAVE flags:0 size:MAX(r.expectedContentLength, 0) words:@[from, file_name(name), u.absoluteString ?: @""] then:^(int how, NSArray<NSString *> *with) {
        NSString *path = how == SAY_PATHS ? with[0] : nil, *wrong = nil; BOOL folder = NO; struct stat there;
        if (path) {
            self.n = s.answering;
            if (!path.absolutePath || ![NSFileManager.defaultManager fileExistsAtPath:path.stringByDeletingLastPathComponent isDirectory:&folder] || !folder) wrong = @"there is no such folder";
            else if (!lstat(path.fileSystemRepresentation, &there)) wrong = TAKEN_NAME;
        }
        if (!path || wrong) { answer(nil); [self end:wrong ? FAILED : CUT_OFF text:wrong]; return; }
        self.path = path;
        self.part = [path.stringByDeletingLastPathComponent stringByAppendingPathComponent:[@".webferatu-" stringByAppendingString:NSUUID.UUID.UUIDString]];
        answer([NSURL fileURLWithPath:self.part isDirectory:NO]);
        [self watch];
    }];
}
- (void)downloadDidFinish:(WKDownload *)d API_AVAILABLE(macos(11.3)) {
    if (self.over) [self clean]; else [self end:DONE text:self.path];
}
- (void)download:(WKDownload *)d didFailWithError:(NSError *)e resumeData:(NSData *)more API_AVAILABLE(macos(11.3)) { [self end:FAILED text:e.localizedDescription]; }
- (void)download:(WKDownload *)d didReceiveAuthenticationChallenge:(NSURLAuthenticationChallenge *)c completionHandler:(void (^)(NSURLSessionAuthChallengeDisposition, NSURLCredential *))answer API_AVAILABLE(macos(11.3)) {
    WFPanel *s = self.panel;
    if (s) [s challenge:c then:answer]; else answer(NSURLSessionAuthChallengeCancelAuthenticationChallenge, nil);
}
@end

void wf_forgets(NSString *store) { [named removeObjectForKey:store]; }

void webferatu_reply(uint64_t window, uint32_t n, uint32_t question, uint32_t how, const uint8_t *text, size_t len) { @autoreleasepool {
    WFPlace *s = wf_find(window, n);
    if (![s isKindOfClass:WFPanel.class]) return;
    [(WFPanel *)s answer:@(question) how:(int)how with:[wf_text(text, len) componentsSeparatedByString:@"\0"]];
} }

void webferatu_stop_file(uint64_t window, uint32_t n, uint32_t question) { @autoreleasepool {
    WFPlace *s = wf_find(window, n);
    if ([s isKindOfClass:WFPanel.class]) for (WFFile *f in ((WFPanel *)s).files.copy) if (f.n == question) [f stop];
} }
