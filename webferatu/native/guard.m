// What a widget may reach. Files, navigation and a saved store are refused in page.m, always.
#include "widget.h"
#import <Network/Network.h>

// Block lists do not cover WebRTC and WebTransport. These two scripts are the second guard, for a WebKit without the names in `leave_out`:
// a page can take the objects out of a new frame before a script runs in it.
NSString *const WF_GUARD =
    @"for(const k of ['RTCPeerConnection','webkitRTCPeerConnection','RTCDataChannel','RTCIceCandidate','RTCSessionDescription','WebTransport','SharedWorker'])"
     "try{Object.defineProperty(self,k,{value:undefined,writable:false,configurable:false})}catch{}";

// macOS would ask the person for these two: no delegate can refuse them before that. Camera and microphone are refused in widget.m.
static NSString *const NO_QUESTIONS =
    @"for(const k of ['SpeechRecognition','webkitSpeechRecognition'])try{Object.defineProperty(self,k,{value:undefined,writable:false,configurable:false})}catch{}"
     "try{Object.defineProperty(MediaDevices.prototype,'getDisplayMedia',{value:()=>Promise.reject(new DOMException('A widget cannot see the screen','NotAllowedError')),writable:false,configurable:false})}catch{}";

static NSString *block(NSString *filter) {
    return [NSString stringWithFormat:@"{\"trigger\":{\"url-filter\":\"%@\"},\"action\":{\"type\":\"block\"}}", filter];
}
static NSString *nothing(void) { return [NSString stringWithFormat:@"[%@]", block(@".*")]; }
static NSString *without(NSArray<NSString *> *hosts) {
    NSMutableArray *all = [NSMutableArray new];
    for (NSString *host in hosts) [all addObject:block([NSString stringWithFormat:@"^[a-z]+://([^/@]*@)?%@\\\\.?[:/]", host])];
    return [NSString stringWithFormat:@"[%@]", [all componentsJoinedByString:@","]];
}
static NSString *not_local(void) {
    return without(@[@"localhost", @"[^/:]*\\\\.localhost", @"127\\\\.[0-9.]+", @"0\\\\.0\\\\.0\\\\.0", @"\\\\[::1?\\\\]", @"\\\\[::ffff:7f[0-9a-f:]+\\\\]"]);
}

bool wf_is_local(NSURL *u) {
    NSString *h = [u.host.lowercaseString stringByTrimmingCharactersInSet:[NSCharacterSet characterSetWithCharactersInString:@"[]."]];
    return h && ([h isEqual:@"localhost"] || [h hasSuffix:@".localhost"] || [h hasPrefix:@"127."] || [h isEqual:@"0.0.0.0"] || [h isEqual:@"::1"] || [h isEqual:@"::"] || [h hasPrefix:@"::ffff:7f"]);
}

static void rules(NSString *name, NSString *json, void (^then)(WKContentRuleList *)) {
    static NSMutableDictionary<NSString *, WKContentRuleList *> *made; static WKContentRuleListStore *store;
    if (!made) {
        made = [NSMutableDictionary new];
        NSURL *folder = [[NSURL fileURLWithPath:NSTemporaryDirectory()] URLByAppendingPathComponent:@"webferatu-rules"];
        [NSFileManager.defaultManager createDirectoryAtURL:folder withIntermediateDirectories:YES attributes:nil error:nil];
        store = [WKContentRuleListStore storeWithURL:folder];
    }
    if (made[name]) { then(made[name]); return; }
    [store compileContentRuleListForIdentifier:name encodedContentRuleList:json completionHandler:^(WKContentRuleList *l, NSError *e) {
        if (l) made[name] = l;
        then(l);
    }];
}

static void in_all_frames(WKWebViewConfiguration *c, NSString *script) {
    [c.userContentController addUserScript:[[WKUserScript alloc] initWithSource:script injectionTime:WKUserScriptInjectionTimeAtDocumentStart forMainFrameOnly:NO inContentWorld:WKContentWorld.pageWorld]];
}

// What a script can only hide, WebKit itself can leave out. Gives back the names that it does not know.
static NSArray<NSString *> *leave_out(WKPreferences *p, NSArray<NSString *> *names) {
    NSMutableArray *left = [names mutableCopy];
    SEL all = NSSelectorFromString(@"_features"), set = NSSelectorFromString(@"_setEnabled:forFeature:"), key = NSSelectorFromString(@"key");
    if (![WKPreferences respondsToSelector:all] || ![p respondsToSelector:set]) return left;
    for (id f in ((NSArray *(*)(id, SEL))[WKPreferences methodForSelector:all])(WKPreferences.class, all))
        if ([f respondsToSelector:key] && [names containsObject:[f valueForKey:@"key"]]) {
            ((void (*)(id, SEL, BOOL, id))[p methodForSelector:set])(p, set, NO, f);
            [left removeObject:[f valueForKey:@"key"]];
        }
    return left;
}

NSArray<NSString *> *wf_guard(WKWebViewConfiguration *c, bool online, bool local, void (^then)(bool)) {
    NSArray *names = @[@"SpeechRecognitionEnabled", @"ScreenCaptureEnabled"];
    // A shared worker does not hear that WebTransport is off, and no script of ours runs in it.
    if (!online || !local) names = [names arrayByAddingObjectsFromArray:@[@"PeerConnectionEnabled", @"WebTransportEnabled", @"SharedWorkerEnabled"]];
    NSArray *left = leave_out(c.preferences, names);
    in_all_frames(c, NO_QUESTIONS);
    if (!online || !local) in_all_frames(c, WF_GUARD);
    if (!online) {
        // Port 9 of this computer: nothing listens there, and no way around it is allowed.
        nw_proxy_config_t p = nw_proxy_config_create_http_connect(nw_endpoint_create_host("127.0.0.1", "9"), NULL);
        nw_proxy_config_set_failover_allowed(p, false);
        c.websiteDataStore.proxyConfigurations = @[p];
    }
    rules(!online ? @"nothing" : local ? @"not-itself" : @"not-local", !online ? nothing() : local ? without(@[@"webferatu\\\\.localhost"]) : not_local(), ^(WKContentRuleList *l) {
        if (l) [c.userContentController addContentRuleList:l];
        then(l != nil);
    });
    return left;
}
