// ##### extgen :: Auto-generated file do not edit!! #####

#import "GMGameplayClipsInternal_ios.h"
#import "native/GMGameplayClipsInternal_exports.h"
#import <objc/runtime.h>


extern "C" const char* extOptGetString(char* _ext, char* _opt);

// Adapter: matches const signature expected by the C++ API
static const char* ExtOptGetString(const char* ext, const char* opt)
{
    return extOptGetString(const_cast<char*>(ext), const_cast<char*>(opt));
}

static BOOL GMIsSubclassOf(Class cls, Class base)
{
    for (Class c = cls; c != Nil; c = class_getSuperclass(c)) {
        if (c == base) return YES;
    }
    return NO;
}

static void GMInjectSelectorsIntoSubclass(Class subclass, Class base)
{
    // Build set of methods already defined on subclass
    unsigned subCount = 0;
    Method *subList = class_copyMethodList(subclass, &subCount);

    CFMutableSetRef owned = CFSetCreateMutable(kCFAllocatorDefault, 0, NULL);
    for (unsigned i = 0; i < subCount; ++i) {
        CFSetAddValue(owned, method_getName(subList[i]));
    }

    // Walk base class methods
    unsigned baseCount = 0;
    Method *baseList = class_copyMethodList(base, &baseCount);

    for (unsigned i = 0; i < baseCount; ++i) {
        SEL sel = method_getName(baseList[i]);
        const char *name = sel_getName(sel);

        // Only inject extension selectors (methods prefixed with __EXT_NATIVE__)
        if (!name || strncmp(name, "__EXT_NATIVE__", 13) != 0) continue;

        // Add only if subclass doesn't already have it
        if (!CFSetContainsValue(owned, sel)) {
            IMP imp = method_getImplementation(baseList[i]);
            const char *types = method_getTypeEncoding(baseList[i]);
            if (class_addMethod(subclass, sel, imp, types)) {
                CFSetAddValue(owned, sel);
            }
        }
    }

    if (subList) free(subList);
    if (baseList) free(baseList);
    if (owned) CFRelease(owned);
}

@implementation GMGameplayClipsInternal

+ (void)load
{
    // Find all loaded classes
    int num = objc_getClassList(NULL, 0);
    if (num <= 0) return;

    Class *classes = (Class *)malloc(sizeof(Class) * (unsigned)num);
    num = objc_getClassList(classes, num);

    Class base = [GMGameplayClipsInternal class];

    for (int i = 0; i < num; ++i) {
        Class cls = classes[i];
        if (cls == base) continue;

        // We only care about direct or indirect subclasses
        if (GMIsSubclassOf(cls, base)) {
            GMInjectSelectorsIntoSubclass(cls, base);
        }
    }

    free(classes);

    gm::details::GMRTRunnerInterface ri{};
    ri.ExtOptGetString = &ExtOptGetString;
    GMExtensionInitialise(&ri, sizeof(ri));
}

- (char*)__EXT_NATIVE__gameplay_clip_get_version
{
    return __EXT_NATIVE__gameplay_clip_get_version();
}
- (double)__EXT_NATIVE__gameplay_clip_is_supported
{
    return __EXT_NATIVE__gameplay_clip_is_supported();
}
- (double)__EXT_NATIVE__gameplay_clip_get_support:(char*)__ret_buffer arg1:(double)__ret_buffer_length
{
    return __EXT_NATIVE__gameplay_clip_get_support(__ret_buffer, __ret_buffer_length);
}
- (char*)__EXT_NATIVE__gameplay_clip_last_error
{
    return __EXT_NATIVE__gameplay_clip_last_error();
}
- (double)__EXT_NATIVE__gameplay_clip_shutdown
{
    return __EXT_NATIVE__gameplay_clip_shutdown();
}
- (double)__EXT_NATIVE__gameplay_clip_start:(char*)__arg_buffer arg1:(double)__arg_buffer_length
{
    return __EXT_NATIVE__gameplay_clip_start(__arg_buffer, __arg_buffer_length);
}
- (double)__EXT_NATIVE__gameplay_clip_stop
{
    return __EXT_NATIVE__gameplay_clip_stop();
}
- (double)__EXT_NATIVE__gameplay_clip_save_last:(char*)__arg_buffer arg1:(double)__arg_buffer_length
{
    return __EXT_NATIVE__gameplay_clip_save_last(__arg_buffer, __arg_buffer_length);
}
- (double)__EXT_NATIVE__gameplay_clip_record_start:(char*)__arg_buffer arg1:(double)__arg_buffer_length
{
    return __EXT_NATIVE__gameplay_clip_record_start(__arg_buffer, __arg_buffer_length);
}
- (double)__EXT_NATIVE__gameplay_clip_record_stop
{
    return __EXT_NATIVE__gameplay_clip_record_stop();
}
- (double)__EXT_NATIVE__gameplay_clip_record_cancel
{
    return __EXT_NATIVE__gameplay_clip_record_cancel();
}
- (double)__EXT_NATIVE__gameplay_clip_set_paused:(double)paused
{
    return __EXT_NATIVE__gameplay_clip_set_paused(paused);
}
- (double)__EXT_NATIVE__gameplay_clip_clear_buffer
{
    return __EXT_NATIVE__gameplay_clip_clear_buffer();
}
- (double)__EXT_NATIVE__gameplay_clip_is_running
{
    return __EXT_NATIVE__gameplay_clip_is_running();
}
- (double)__EXT_NATIVE__gameplay_clip_is_recording
{
    return __EXT_NATIVE__gameplay_clip_is_recording();
}
- (double)__EXT_NATIVE__gameplay_clip_get_stats:(char*)__ret_buffer arg1:(double)__ret_buffer_length
{
    return __EXT_NATIVE__gameplay_clip_get_stats(__ret_buffer, __ret_buffer_length);
}
- (double)__EXT_NATIVE__gameplay_clip_share:(char*)__arg_buffer arg1:(double)__arg_buffer_length
{
    return __EXT_NATIVE__gameplay_clip_share(__arg_buffer, __arg_buffer_length);
}
- (double)__EXT_NATIVE__gameplay_clip_download:(char*)path
{
    return __EXT_NATIVE__gameplay_clip_download(path);
}
- (char*)__EXT_NATIVE__gameplay_clip_get_url:(char*)path
{
    return __EXT_NATIVE__gameplay_clip_get_url(path);
}
- (double)__EXT_NATIVE__gameplay_clip_delete:(char*)path
{
    return __EXT_NATIVE__gameplay_clip_delete(path);
}
- (double)__EXT_NATIVE__gameplay_clip_core_set_folder:(char*)folder
{
    return __EXT_NATIVE__gameplay_clip_core_set_folder(folder);
}
- (double)__EXT_NATIVE__gameplay_clip_core_set_graphics:(double)device arg1:(double)context
{
    return __EXT_NATIVE__gameplay_clip_core_set_graphics(device, context);
}
- (double)__EXT_NATIVE__gameplay_clip_core_frame_due:(double)source_width arg1:(double)source_height arg2:(double)screen
{
    return __EXT_NATIVE__gameplay_clip_core_frame_due(source_width, source_height, screen);
}
- (double)__EXT_NATIVE__gameplay_clip_core_frame_size
{
    return __EXT_NATIVE__gameplay_clip_core_frame_size();
}
- (double)__EXT_NATIVE__gameplay_clip_core_copy_screen:(double)step arg1:(double)width arg2:(double)height
{
    return __EXT_NATIVE__gameplay_clip_core_copy_screen(step, width, height);
}
- (double)__EXT_NATIVE__gameplay_clip_core_frame_swapped
{
    return __EXT_NATIVE__gameplay_clip_core_frame_swapped();
}
- (double)__EXT_NATIVE__gameplay_clip_core_frame_add:(double)microseconds
{
    return __EXT_NATIVE__gameplay_clip_core_frame_add(microseconds);
}
- (double)__EXT_NATIVE__GMGameplayClips_invocation_handler:(char*)__arg_buffer arg1:(double)__arg_buffer_length
{
    return __EXT_NATIVE__GMGameplayClips_invocation_handler(__arg_buffer, __arg_buffer_length);
}
@end

