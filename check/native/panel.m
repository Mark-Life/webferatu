// What only a panel has: a store on disk, file windows, and a second start of this program.
#import <AppKit/AppKit.h>
#import <WebKit/WebKit.h>
#import <QuartzCore/QuartzCore.h>
#include <crt_externs.h>
#include <dlfcn.h>
#include <mach-o/dyld.h>
#include <objc/runtime.h>
#include <spawn.h>
#include <stdint.h>
#include <sys/wait.h>
#include <unistd.h>

WKWebView *check_page(uint64_t h);
extern NSUUID *wf_store_id(NSString *name);
static NSString *text(const uint8_t *s, size_t len) { return [[NSString alloc] initWithBytes:s length:len encoding:NSUTF8StringEncoding]; }

uint32_t check_hidden(uint64_t h) { return check_page(h).hidden; }

// Without an answer of ours WebKit would go to the keychain of the person, so nothing may be tried then.
uint32_t check_answers_for_keychain(uint64_t h) { @autoreleasepool {
    WKWebsiteDataStore *s = check_page(h).configuration.websiteDataStore; SEL key = NSSelectorFromString(@"webCryptoMasterKey:");
    return [[s valueForKey:@"_delegate"] respondsToSelector:key] && [(id)check_page(h).navigationDelegate respondsToSelector:NSSelectorFromString(@"_webCryptoMasterKeyForWebView:completionHandler:")];
} }

// A key that belongs to no window, as one of those that waited for a page while the person went on: WebKit sends what the page leaves to the app again.
void check_lost_key(uint64_t h, uint32_t n) {
    for (NSView *v in check_page(h).window.contentView.subviews) if ([v.className isEqual:@"WFSlot"] && [[v valueForKey:@"n"] unsignedIntValue] == n)
        [(NSView *)[v valueForKey:@"page"] keyDown:[NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:0 timestamp:0 windowNumber:0 context:nil characters:@"q" charactersIgnoringModifiers:@"q" isARepeat:NO keyCode:12]];
}

static uint32_t windows, located;
static void locate(id k, SEL s) { located++; }
static id none(id k, SEL s) { windows++; return nil; }
uint32_t check_catch_file_windows(void) {
    Method o = class_getClassMethod(NSOpenPanel.class, @selector(openPanel)), s = class_getClassMethod(NSSavePanel.class, @selector(savePanel));
    if (!o || !s) return 0;
    dlopen("/System/Library/Frameworks/CoreLocation.framework/CoreLocation", RTLD_NOW);
    for (NSString *call in @[@"startUpdatingLocation", @"requestLocation", @"requestWhenInUseAuthorization", @"requestAlwaysAuthorization"]) {
        Method m = class_getInstanceMethod(NSClassFromString(@"CLLocationManager"), NSSelectorFromString(call));
        if (!m) return 0;
        method_setImplementation(m, (IMP)locate);
    }
    method_setImplementation(o, (IMP)none); method_setImplementation(s, (IMP)none);
    return 1;
}
uint32_t check_file_windows(void) { return windows + located; }

static pid_t child;
// This program again: `--stored NAME PORT PATH`. What its panel has for a title is its answer.
static NSPipe *said;
uint32_t check_again(const uint8_t *name, size_t len, uint32_t port, const uint8_t *path, size_t path_len) { @autoreleasepool {
    char me[4096]; uint32_t size = sizeof me; if (_NSGetExecutablePath(me, &size)) return 0;
    char *args[] = { me, "--stored", strdup(text(name, len).UTF8String), strdup([NSString stringWithFormat:@"%u", port].UTF8String), strdup(text(path, path_len).UTF8String), NULL };
    said = [NSPipe pipe];
    posix_spawn_file_actions_t f; posix_spawn_file_actions_init(&f);
    posix_spawn_file_actions_adddup2(&f, said.fileHandleForWriting.fileDescriptor, 1);
    return !posix_spawn(&child, me, &f, NULL, args, *_NSGetEnviron());
} }
// 0 while it runs.
uint32_t check_again_said(uint8_t *out, size_t len) { @autoreleasepool {
    int how; if (waitpid(child, &how, WNOHANG) != child) return 0;
    if (how) fprintf(stderr, "       the second program ended with %x\n", how);
    [said.fileHandleForWriting closeFile];
    NSData *d = [said.fileHandleForReading readDataToEndOfFile];
    [d getBytes:out length:MIN(d.length, len)];
    return (uint32_t)MIN(d.length, len) ?: 1;
} }
void check_say(const uint8_t *s, size_t len) { write(1, s, len); _exit(0); }

// The folders around the stores go too, as soon as nothing is in them.
static NSString *folder(void) { return [NSHomeDirectory() stringByAppendingPathComponent:[NSString stringWithFormat:@"Library/WebKit/%@", NSProcessInfo.processInfo.processName]]; }
uint32_t check_past_proxies(uint64_t h) { return 0; }
uint32_t check_panel_browser(uint64_t h, uint32_t what) { return 0; }
uint32_t check_on_disk(const uint8_t *name, size_t len) { @autoreleasepool {
    NSString *at = [folder() stringByAppendingFormat:@"/WebsiteDataStore/%@", wf_store_id(text(name, len)).UUIDString.lowercaseString];
    rmdir([folder() stringByAppendingPathComponent:@"WebsiteDataStore"].fileSystemRepresentation); rmdir(folder().fileSystemRepresentation);
    return [NSFileManager.defaultManager fileExistsAtPath:at] || [NSFileManager.defaultManager fileExistsAtPath:[at.stringByDeletingLastPathComponent stringByAppendingPathComponent:wf_store_id(text(name, len)).UUIDString]];
} }
void check_remove_store(const uint8_t *name, size_t len) { @autoreleasepool {
    if (@available(macOS 14, *)) [WKWebsiteDataStore removeDataStoreForIdentifier:wf_store_id(text(name, len)) completionHandler:^(NSError *e) {}];
} }

uint32_t check_ghosts(uint64_t h) { uint32_t n = 0; for (NSView *v in check_page(h).superview.subviews) n += [v.className isEqual:@"WFGhost"]; return n; }
float check_ghost_wide(uint64_t h) { for (NSView *v in check_page(h).superview.subviews) if ([v.className isEqual:@"WFGhost"]) return NSInsetRect([[v valueForKey:@"around"] frame], 3, 3).size.width; return 0; }
uint32_t check_pointers(uint64_t h) { uint32_t n = 0; for (NSView *v in check_page(h).superview.subviews) n += [v.className isEqual:@"WFPointer"]; return n; }
void check_magnify(uint64_t h, float by) { [check_page(h) setMagnification:by centeredAtPoint:NSZeroPoint]; }
float check_outline(uint64_t h, uint32_t what) {
    for (NSView *v in check_page(h).superview.subviews) if ([v.className isEqual:@"WFPointer"]) {
        CALayer *l = [v valueForKey:@"frame_of_it"]; NSRect r = NSInsetRect(l.frame, 2, 2);
        return l.hidden ? -1 : (float)((double[4]){ r.origin.x, r.origin.y, r.size.width, r.size.height })[what & 3];
    }
    return -1;
}
uint32_t check_part(const uint8_t *folder, size_t len, const uint8_t *name, size_t name_len) { return 0; }
uint32_t check_part_ended(void) { return 2; }
