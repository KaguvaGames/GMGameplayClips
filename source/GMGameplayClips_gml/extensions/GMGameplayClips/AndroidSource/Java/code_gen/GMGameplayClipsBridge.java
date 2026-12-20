package com.gamemaker.ExtensionCore.ExtBridge;
import java.lang.String;
import java.nio.ByteBuffer;
import ${YYAndroidPackageName}.GMExtUtils;

public final class GMGameplayClipsBridge {
    static {
        // this is the extension lib name
        System.loadLibrary("GMGameplayClips");
        nativeRegister();
    }
    // this registers the native functions on the C++ layer
    private static native void nativeRegister();

    public static String __EXT_JAVA__GetExtensionOption(String extName, String optName)
    {
        return GMExtUtils.GetExtensionOption(extName, optName);
    }

    public static native double __EXT_JNI__GMGameplayClips_invocation_handler(ByteBuffer __ret_buffer, double __ret_buffer_length);
    public static native String __EXT_JNI__gameplay_clip_get_version();
    public static native double __EXT_JNI__gameplay_clip_is_supported();
    public static native double __EXT_JNI__gameplay_clip_get_support(ByteBuffer __ret_buffer, double __ret_buffer_length);
    public static native String __EXT_JNI__gameplay_clip_last_error();
    public static native double __EXT_JNI__gameplay_clip_shutdown();
    public static native double __EXT_JNI__gameplay_clip_start(ByteBuffer __arg_buffer, double __arg_buffer_length);
    public static native double __EXT_JNI__gameplay_clip_stop();
    public static native double __EXT_JNI__gameplay_clip_save_last(ByteBuffer __arg_buffer, double __arg_buffer_length);
    public static native double __EXT_JNI__gameplay_clip_record_start(ByteBuffer __arg_buffer, double __arg_buffer_length);
    public static native double __EXT_JNI__gameplay_clip_record_stop();
    public static native double __EXT_JNI__gameplay_clip_record_cancel();
    public static native double __EXT_JNI__gameplay_clip_set_paused(double paused);
    public static native double __EXT_JNI__gameplay_clip_clear_buffer();
    public static native double __EXT_JNI__gameplay_clip_is_running();
    public static native double __EXT_JNI__gameplay_clip_is_recording();
    public static native double __EXT_JNI__gameplay_clip_get_stats(ByteBuffer __ret_buffer, double __ret_buffer_length);
    public static native double __EXT_JNI__gameplay_clip_share(ByteBuffer __arg_buffer, double __arg_buffer_length);
    public static native double __EXT_JNI__gameplay_clip_download(String path);
    public static native String __EXT_JNI__gameplay_clip_get_url(String path);
    public static native double __EXT_JNI__gameplay_clip_delete(String path);
    public static native double __EXT_JNI__gameplay_clip_core_set_folder(String folder);
    public static native double __EXT_JNI__gameplay_clip_core_set_graphics(double device, double context);
    public static native double __EXT_JNI__gameplay_clip_core_frame_due(double source_width, double source_height, double screen);
    public static native double __EXT_JNI__gameplay_clip_core_frame_size();
    public static native double __EXT_JNI__gameplay_clip_core_copy_screen(double step, double width, double height);
    public static native double __EXT_JNI__gameplay_clip_core_frame_swapped();
    public static native double __EXT_JNI__gameplay_clip_core_frame_add(double microseconds);
}