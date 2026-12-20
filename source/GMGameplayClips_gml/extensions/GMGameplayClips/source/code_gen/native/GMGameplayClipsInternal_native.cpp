// ##### extgen :: Auto-generated file do not edit!! #####

#include "GMGameplayClipsInternal_native.h"
#include "GMGameplayClipsInternal_exports.h"

using namespace gm_structs;
using namespace gm::wire::codec;

static gm::runtime::DispatchQueue __dispatch_queue;

// Internal function used for fetching dispatched function calls to GML
GMEXPORT double __EXT_NATIVE__GMGameplayClips_invocation_handler(char* __ret_buffer, double __ret_buffer_length)
{
    gm::byteio::BufferWriter __bw{ __ret_buffer, static_cast<size_t>(__ret_buffer_length) };
    return __dispatch_queue.fetch(__bw);
}

GMEXPORT char* __EXT_NATIVE__gameplay_clip_get_version()
{
    static std::string __result;
    __result = gameplay_clip_get_version();
    return (char*)__result.c_str();
}

GMEXPORT double __EXT_NATIVE__gameplay_clip_is_supported()
{
    auto&& __result = gameplay_clip_is_supported();
    return static_cast<double>(__result);
}

GMEXPORT double __EXT_NATIVE__gameplay_clip_get_support(char* __ret_buffer, double __ret_buffer_length)
{
    auto&& __result = gameplay_clip_get_support();
    gm::byteio::BufferWriter __bw{__ret_buffer, static_cast<size_t>(__ret_buffer_length)};

    // return: __result, type: struct GameplayClipSupport
    gm::wire::codec::writeValue(__bw, __result);
    return 0;
}

GMEXPORT char* __EXT_NATIVE__gameplay_clip_last_error()
{
    static std::string __result;
    __result = gameplay_clip_last_error();
    return (char*)__result.c_str();
}

GMEXPORT double __EXT_NATIVE__gameplay_clip_shutdown()
{
    auto&& __result = gameplay_clip_shutdown();
    return static_cast<double>(__result);
}

GMEXPORT double __EXT_NATIVE__gameplay_clip_start(char* __arg_buffer, double __arg_buffer_length)
{
    gm::byteio::BufferReader __br{__arg_buffer, static_cast<size_t>(__arg_buffer_length)};

    // field: options, type: optional<struct GameplayClipOptions>
    std::optional<gm_structs::GameplayClipOptions> options = gm::wire::codec::readOptional<gm_structs::GameplayClipOptions>(__br);

    // field: callback, type: optional<Function>
    std::optional<gm::wire::GMFunction> callback = std::nullopt;
    if (gm::wire::codec::readValue<bool>(__br))
    {
        callback = gm::wire::codec::readFunction(__br, &__dispatch_queue);
    }

    auto&& __result = gameplay_clip_start(options, callback);
    return static_cast<double>(__result);
}

GMEXPORT double __EXT_NATIVE__gameplay_clip_stop()
{
    auto&& __result = gameplay_clip_stop();
    return static_cast<double>(__result);
}

GMEXPORT double __EXT_NATIVE__gameplay_clip_save_last(char* __arg_buffer, double __arg_buffer_length)
{
    gm::byteio::BufferReader __br{__arg_buffer, static_cast<size_t>(__arg_buffer_length)};

    // field: path, type: String
    std::string_view path = gm::wire::codec::readValue<std::string_view>(__br);

    // field: seconds, type: Float64
    double seconds = gm::wire::codec::readValue<double>(__br);

    // field: callback, type: optional<Function>
    std::optional<gm::wire::GMFunction> callback = std::nullopt;
    if (gm::wire::codec::readValue<bool>(__br))
    {
        callback = gm::wire::codec::readFunction(__br, &__dispatch_queue);
    }

    auto&& __result = gameplay_clip_save_last(path, seconds, callback);
    return static_cast<double>(__result);
}

GMEXPORT double __EXT_NATIVE__gameplay_clip_record_start(char* __arg_buffer, double __arg_buffer_length)
{
    gm::byteio::BufferReader __br{__arg_buffer, static_cast<size_t>(__arg_buffer_length)};

    // field: path, type: String
    std::string_view path = gm::wire::codec::readValue<std::string_view>(__br);

    // field: callback, type: optional<Function>
    std::optional<gm::wire::GMFunction> callback = std::nullopt;
    if (gm::wire::codec::readValue<bool>(__br))
    {
        callback = gm::wire::codec::readFunction(__br, &__dispatch_queue);
    }

    auto&& __result = gameplay_clip_record_start(path, callback);
    return static_cast<double>(__result);
}

GMEXPORT double __EXT_NATIVE__gameplay_clip_record_stop()
{
    auto&& __result = gameplay_clip_record_stop();
    return static_cast<double>(__result);
}

GMEXPORT double __EXT_NATIVE__gameplay_clip_record_cancel()
{
    auto&& __result = gameplay_clip_record_cancel();
    return static_cast<double>(__result);
}

GMEXPORT double __EXT_NATIVE__gameplay_clip_set_paused(double paused)
{
    auto&& __result = gameplay_clip_set_paused(static_cast<bool>(paused));
    return static_cast<double>(__result);
}

GMEXPORT double __EXT_NATIVE__gameplay_clip_clear_buffer()
{
    auto&& __result = gameplay_clip_clear_buffer();
    return static_cast<double>(__result);
}

GMEXPORT double __EXT_NATIVE__gameplay_clip_is_running()
{
    auto&& __result = gameplay_clip_is_running();
    return static_cast<double>(__result);
}

GMEXPORT double __EXT_NATIVE__gameplay_clip_is_recording()
{
    auto&& __result = gameplay_clip_is_recording();
    return static_cast<double>(__result);
}

GMEXPORT double __EXT_NATIVE__gameplay_clip_get_stats(char* __ret_buffer, double __ret_buffer_length)
{
    auto&& __result = gameplay_clip_get_stats();
    gm::byteio::BufferWriter __bw{__ret_buffer, static_cast<size_t>(__ret_buffer_length)};

    // return: __result, type: struct GameplayClipStats
    gm::wire::codec::writeValue(__bw, __result);
    return 0;
}

GMEXPORT double __EXT_NATIVE__gameplay_clip_share(char* __arg_buffer, double __arg_buffer_length)
{
    gm::byteio::BufferReader __br{__arg_buffer, static_cast<size_t>(__arg_buffer_length)};

    // field: path, type: String
    std::string_view path = gm::wire::codec::readValue<std::string_view>(__br);

    // field: text, type: String
    std::string_view text = gm::wire::codec::readValue<std::string_view>(__br);

    // field: callback, type: optional<Function>
    std::optional<gm::wire::GMFunction> callback = std::nullopt;
    if (gm::wire::codec::readValue<bool>(__br))
    {
        callback = gm::wire::codec::readFunction(__br, &__dispatch_queue);
    }

    auto&& __result = gameplay_clip_share(path, text, callback);
    return static_cast<double>(__result);
}

GMEXPORT double __EXT_NATIVE__gameplay_clip_download(char* path)
{
    auto&& __result = gameplay_clip_download(path);
    return static_cast<double>(__result);
}

GMEXPORT char* __EXT_NATIVE__gameplay_clip_get_url(char* path)
{
    static std::string __result;
    __result = gameplay_clip_get_url(path);
    return (char*)__result.c_str();
}

GMEXPORT double __EXT_NATIVE__gameplay_clip_delete(char* path)
{
    auto&& __result = gameplay_clip_delete(path);
    return static_cast<double>(__result);
}

GMEXPORT double __EXT_NATIVE__gameplay_clip_core_set_folder(char* folder)
{
    auto&& __result = gameplay_clip_core_set_folder(folder);
    return static_cast<double>(__result);
}

GMEXPORT double __EXT_NATIVE__gameplay_clip_core_set_graphics(double device, double context)
{
    auto&& __result = gameplay_clip_core_set_graphics(static_cast<double>(device), static_cast<double>(context));
    return static_cast<double>(__result);
}

GMEXPORT double __EXT_NATIVE__gameplay_clip_core_frame_due(double source_width, double source_height, double screen)
{
    auto&& __result = gameplay_clip_core_frame_due(static_cast<double>(source_width), static_cast<double>(source_height), static_cast<double>(screen));
    return static_cast<double>(__result);
}

GMEXPORT double __EXT_NATIVE__gameplay_clip_core_frame_size()
{
    auto&& __result = gameplay_clip_core_frame_size();
    return static_cast<double>(__result);
}

GMEXPORT double __EXT_NATIVE__gameplay_clip_core_copy_screen(double step, double width, double height)
{
    auto&& __result = gameplay_clip_core_copy_screen(static_cast<double>(step), static_cast<double>(width), static_cast<double>(height));
    return static_cast<double>(__result);
}

GMEXPORT double __EXT_NATIVE__gameplay_clip_core_frame_swapped()
{
    auto&& __result = gameplay_clip_core_frame_swapped();
    return static_cast<double>(__result);
}

GMEXPORT double __EXT_NATIVE__gameplay_clip_core_frame_add(double microseconds)
{
    auto&& __result = gameplay_clip_core_frame_add(static_cast<double>(microseconds));
    return static_cast<double>(__result);
}

