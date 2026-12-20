// GMGameplayClips on Mac and iPhone: what the system can do, the share menu, names of threads
#include "core/gc_tap.h"

#import <Foundation/Foundation.h>
#import <TargetConditionals.h>
#if TARGET_OS_IPHONE
#import <UIKit/UIKit.h>
#else
#import <AppKit/AppKit.h>
#endif

#include <atomic>
#include <pthread.h>

namespace
{
    NSString* ns(const std::string& s)
    {
        NSString* r = [NSString stringWithUTF8String:s.c_str()];
        return r ? r : @"";
    }
    std::string str(NSString* s) { return s ? std::string(s.UTF8String) : std::string(); }
    gmgc::Event event(std::int32_t error, const std::string& message)
    {
        gmgc::Event e;
        e.type = error == gmgc::Ok ? gmgc::Shared : gmgc::Failed;
        e.error = error;
        e.message = message;
        return e;
    }
    std::atomic<bool> g_open{false};
}

#if !TARGET_OS_IPHONE
@interface GMGameplayClipsPicker : NSObject <NSSharingServicePickerDelegate, NSSharingServiceDelegate>
{
@public
    gmgc::Callback done;
    NSWindow* window;
    NSString* chosen;
}
- (void)end:(std::int32_t)error message:(const std::string&)message;
@end

static GMGameplayClipsPicker* g_delegate = nil;    // AppKit keeps weak references
static NSSharingServicePicker* g_picker = nil;

@implementation GMGameplayClipsPicker
- (void)end:(std::int32_t)error message:(const std::string&)message
{
    gmgc::Callback d = std::move(done);
    done = nullptr;
    if (g_delegate == self) { g_delegate = nil; g_picker = nil; g_open = false; }
    if (d) d(event(error, message));
}
- (void)sharingServicePicker:(NSSharingServicePicker*)picker didChooseSharingService:(NSSharingService*)service
{
    (void)picker;
    if (!service) { [self end:gmgc::Cancelled message:"the player closed the share menu"]; return; }
    chosen = service.title ? service.title : @"";
    // a service that never reports back must not keep the menu busy
    __weak GMGameplayClipsPicker* me = self;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 300 * static_cast<int64_t>(NSEC_PER_SEC)), dispatch_get_main_queue(), ^{
        GMGameplayClipsPicker* s = me;
        if (s) [s end:gmgc::Ok message:str(s->chosen)];
    });
}
- (id<NSSharingServiceDelegate>)sharingServicePicker:(NSSharingServicePicker*)picker delegateForSharingService:(NSSharingService*)service
{
    (void)picker;
    (void)service;
    return self;
}
- (NSWindow*)sharingService:(NSSharingService*)service sourceWindowForShareItems:(NSArray*)items sharingContentScope:(NSSharingContentScope*)scope
{
    (void)service;
    (void)items;
    (void)scope;
    return window;
}
- (void)sharingService:(NSSharingService*)service didShareItems:(NSArray*)items
{
    (void)items;
    [self end:gmgc::Ok message:str(service.title ? service.title : chosen)];
}
- (void)sharingService:(NSSharingService*)service didFailToShareItems:(NSArray*)items error:(NSError*)error
{
    (void)service;
    (void)items;
    const bool cancelled = [error.domain isEqualToString:NSCocoaErrorDomain] && error.code == NSUserCancelledError;
    [self end:cancelled ? gmgc::Cancelled : gmgc::NotSupported message:str(error.localizedDescription)];
}
@end
#endif

namespace gmgc
{
    Support platform::support()
    {
        Support s;
        s.video = s.sound_codec_ok = s.share_menu = true;
        s.video_codec = VideoCodec::H264;
        s.sound_codec = SoundCodec::Aac;
        s.sound = tap::is_ready();
        if (!s.sound) s.sound_reason = "the game's sound can't be reached here";
        return s;
    }

    void platform::share(const std::string& path, const std::string& text, Callback done)
    {
        if (g_open.exchange(true)) { if (done) done(event(Busy, "the share menu is already open")); return; }
        const std::string p = path, t = text;
        dispatch_async(dispatch_get_main_queue(), ^{
            NSMutableArray* items = [NSMutableArray array];
            if (!t.empty()) [items addObject:ns(t)];
            [items addObject:[NSURL fileURLWithPath:ns(p)]];
#if TARGET_OS_IPHONE
            UIWindow* window = nil;
            for (UIScene* scene in UIApplication.sharedApplication.connectedScenes)
                if ([scene isKindOfClass:[UIWindowScene class]])
                    for (UIWindow* w in static_cast<UIWindowScene*>(scene).windows)
                        if (w.isKeyWindow) window = w;
            if (!window) window = UIApplication.sharedApplication.delegate.window;
            UIViewController* host = window.rootViewController;
            while (host.presentedViewController && !host.presentedViewController.isBeingDismissed) host = host.presentedViewController;
            if (!host) { g_open = false; if (done) done(event(NotSupported, "there is no window")); return; }
            UIActivityViewController* menu = [[UIActivityViewController alloc] initWithActivityItems:items applicationActivities:nil];
            menu.completionWithItemsHandler = ^(UIActivityType kind, BOOL completed, NSArray* returned, NSError* error) {
                (void)returned;
                // also called when one of the menu's own screens closes: only the end counts
                if (!g_open.exchange(false) || !done) return;
                if (error) done(event(NotSupported, str(error.localizedDescription)));
                else if (!completed) done(event(Cancelled, "the player closed the share menu"));
                else done(event(Ok, str(kind)));
            };
            if (UIPopoverPresentationController* pop = menu.popoverPresentationController)    // iPad
            {
                pop.sourceView = host.view;
                pop.sourceRect = CGRectMake(CGRectGetMidX(host.view.bounds), CGRectGetMidY(host.view.bounds), 1, 1);
                pop.permittedArrowDirections = static_cast<UIPopoverArrowDirection>(0);
            }
            [host presentViewController:menu animated:YES completion:nil];
#else
            NSWindow* w = NSApp.keyWindow ? NSApp.keyWindow : NSApp.mainWindow;
            if (!w) for (NSWindow* i in NSApp.windows) if (i.isVisible) { w = i; break; }
            NSView* view = w.contentView;
            if (!view) { g_open = false; if (done) done(event(NotSupported, "there is no window")); return; }
            GMGameplayClipsPicker* d = [GMGameplayClipsPicker new];
            d->done = done;
            d->window = w;
            g_delegate = d;
            g_picker = [[NSSharingServicePicker alloc] initWithItems:items];
            g_picker.delegate = d;
            [g_picker showRelativeToRect:NSMakeRect(NSMidX(view.bounds), NSMidY(view.bounds), 1, 1) ofView:view preferredEdge:NSRectEdgeMinY];
#endif
        });
    }

    void platform::name_thread(const char* name)
    {
        pthread_setname_np(name);
        pthread_set_qos_class_self_np(QOS_CLASS_USER_INITIATED, 0);    // below the game's own thread
    }
}
