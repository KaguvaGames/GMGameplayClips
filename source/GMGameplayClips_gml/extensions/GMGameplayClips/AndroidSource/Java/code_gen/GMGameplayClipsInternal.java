package ${YYAndroidPackageName};
import static com.gamemaker.ExtensionCore.ExtBridge.GMGameplayClipsBridge.*;
import java.lang.String;
import java.nio.ByteBuffer;

public class GMGameplayClipsInternal extends RunnerSocial {
    public double __EXT_NATIVE__GMGameplayClips_invocation_handler(ByteBuffer __ret_buffer, double __ret_buffer_length)
    {
        return __EXT_JNI__GMGameplayClips_invocation_handler(__ret_buffer, __ret_buffer_length);
    }
    public String __EXT_NATIVE__gameplay_clip_get_version()
    {
        return __EXT_JNI__gameplay_clip_get_version();
    }
    public double __EXT_NATIVE__gameplay_clip_is_supported()
    {
        return __EXT_JNI__gameplay_clip_is_supported();
    }
    public double __EXT_NATIVE__gameplay_clip_get_support(ByteBuffer __ret_buffer, double __ret_buffer_length)
    {
        return __EXT_JNI__gameplay_clip_get_support(__ret_buffer, __ret_buffer_length);
    }
    public String __EXT_NATIVE__gameplay_clip_last_error()
    {
        return __EXT_JNI__gameplay_clip_last_error();
    }
    public double __EXT_NATIVE__gameplay_clip_shutdown()
    {
        return __EXT_JNI__gameplay_clip_shutdown();
    }
    public double __EXT_NATIVE__gameplay_clip_start(ByteBuffer __arg_buffer, double __arg_buffer_length)
    {
        return __EXT_JNI__gameplay_clip_start(__arg_buffer, __arg_buffer_length);
    }
    public double __EXT_NATIVE__gameplay_clip_stop()
    {
        return __EXT_JNI__gameplay_clip_stop();
    }
    public double __EXT_NATIVE__gameplay_clip_save_last(ByteBuffer __arg_buffer, double __arg_buffer_length)
    {
        return __EXT_JNI__gameplay_clip_save_last(__arg_buffer, __arg_buffer_length);
    }
    public double __EXT_NATIVE__gameplay_clip_record_start(ByteBuffer __arg_buffer, double __arg_buffer_length)
    {
        return __EXT_JNI__gameplay_clip_record_start(__arg_buffer, __arg_buffer_length);
    }
    public double __EXT_NATIVE__gameplay_clip_record_stop()
    {
        return __EXT_JNI__gameplay_clip_record_stop();
    }
    public double __EXT_NATIVE__gameplay_clip_record_cancel()
    {
        return __EXT_JNI__gameplay_clip_record_cancel();
    }
    public double __EXT_NATIVE__gameplay_clip_set_paused(double paused)
    {
        return __EXT_JNI__gameplay_clip_set_paused(paused);
    }
    public double __EXT_NATIVE__gameplay_clip_clear_buffer()
    {
        return __EXT_JNI__gameplay_clip_clear_buffer();
    }
    public double __EXT_NATIVE__gameplay_clip_is_running()
    {
        return __EXT_JNI__gameplay_clip_is_running();
    }
    public double __EXT_NATIVE__gameplay_clip_is_recording()
    {
        return __EXT_JNI__gameplay_clip_is_recording();
    }
    public double __EXT_NATIVE__gameplay_clip_get_stats(ByteBuffer __ret_buffer, double __ret_buffer_length)
    {
        return __EXT_JNI__gameplay_clip_get_stats(__ret_buffer, __ret_buffer_length);
    }
    public double __EXT_NATIVE__gameplay_clip_share(ByteBuffer __arg_buffer, double __arg_buffer_length)
    {
        return __EXT_JNI__gameplay_clip_share(__arg_buffer, __arg_buffer_length);
    }
    public double __EXT_NATIVE__gameplay_clip_download(String path)
    {
        return __EXT_JNI__gameplay_clip_download(path);
    }
    public String __EXT_NATIVE__gameplay_clip_get_url(String path)
    {
        return __EXT_JNI__gameplay_clip_get_url(path);
    }
    public double __EXT_NATIVE__gameplay_clip_delete(String path)
    {
        return __EXT_JNI__gameplay_clip_delete(path);
    }
    public double __EXT_NATIVE__gameplay_clip_core_set_folder(String folder)
    {
        return __EXT_JNI__gameplay_clip_core_set_folder(folder);
    }
    public double __EXT_NATIVE__gameplay_clip_core_set_graphics(double device, double context)
    {
        return __EXT_JNI__gameplay_clip_core_set_graphics(device, context);
    }
    public double __EXT_NATIVE__gameplay_clip_core_frame_due(double source_width, double source_height, double screen)
    {
        return __EXT_JNI__gameplay_clip_core_frame_due(source_width, source_height, screen);
    }
    public double __EXT_NATIVE__gameplay_clip_core_frame_size()
    {
        return __EXT_JNI__gameplay_clip_core_frame_size();
    }
    public double __EXT_NATIVE__gameplay_clip_core_copy_screen(double step, double width, double height)
    {
        return __EXT_JNI__gameplay_clip_core_copy_screen(step, width, height);
    }
    public double __EXT_NATIVE__gameplay_clip_core_frame_swapped()
    {
        return __EXT_JNI__gameplay_clip_core_frame_swapped();
    }
    public double __EXT_NATIVE__gameplay_clip_core_frame_add(double microseconds)
    {
        return __EXT_JNI__gameplay_clip_core_frame_add(microseconds);
    }
}