package ${YYAndroidPackageName};

import android.content.Intent;

import com.gamemaker.gameplayclips.GMGameplayClipsShare;

// The gameplay_clip_* functions are C++ (GMGameplayClipsInternal calls them). Only the share menu needs Java.
public class GMGameplayClips extends GMGameplayClipsInternal {
    public GMGameplayClips() { GMGameplayClipsShare.start(RunnerActivity.CurrentActivity); }

    @Override
    public void onActivityResult(int requestCode, int resultCode, Intent data) { GMGameplayClipsShare.result(requestCode); }
}
