package com.gamemaker.gameplayclips;

import android.app.Activity;
import android.app.PendingIntent;
import android.content.BroadcastReceiver;
import android.content.ClipData;
import android.content.ComponentName;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.net.Uri;
import android.os.Build;
import android.os.Handler;
import android.os.Looper;

import java.io.File;
import java.nio.charset.StandardCharsets;

/** The system's share menu for a saved clip. The other app may read that one file (GMGameplayClipsProvider), nothing else. */
public final class GMGameplayClipsShare {
    private static final int REQUEST = 0x6C70;
    private static final int OK = 0, NOT_SUPPORTED = -1, FILE_NOT_FOUND = -10, CANCELLED = -12;
    private static Activity activity;
    private static boolean open, listening;

    static { System.loadLibrary("GMGameplayClips"); }
    private static native void attach();
    private static native void done(int error, String message);

    private GMGameplayClipsShare() { }

    public static void start(Activity a) {
        activity = a;
        attach();
    }

    // Called by the C++ side
    static void share(byte[] path, byte[] text) {
        final File file = new File(new String(path, StandardCharsets.UTF_8));
        final String words = new String(text, StandardCharsets.UTF_8);
        new Handler(Looper.getMainLooper()).post(() -> {
            Activity a = activity;
            if (a == null) { done(NOT_SUPPORTED, "there is no window"); return; }
            try {
                Uri uri = GMGameplayClipsProvider.uriFor(a, file);
                if (uri == null) { done(FILE_NOT_FOUND, "only clips in the game's own folders can be shared"); return; }
                Intent send = new Intent(Intent.ACTION_SEND).setType("video/mp4").putExtra(Intent.EXTRA_STREAM, uri);
                if (!words.isEmpty()) send.putExtra(Intent.EXTRA_TEXT, words);
                send.setClipData(ClipData.newUri(a.getContentResolver(), file.getName(), uri));
                send.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION);
                Intent chooser;
                if (Build.VERSION.SDK_INT >= 22) {
                    String action = a.getPackageName() + ".GMGAMEPLAYCLIPS_CHOSEN";
                    listen(a.getApplicationContext(), action);
                    int flags = PendingIntent.FLAG_UPDATE_CURRENT | (Build.VERSION.SDK_INT >= 31 ? PendingIntent.FLAG_MUTABLE : 0);
                    PendingIntent chosen = PendingIntent.getBroadcast(a, REQUEST, new Intent(action).setPackage(a.getPackageName()), flags);
                    chooser = Intent.createChooser(send, null, chosen.getIntentSender());
                } else chooser = Intent.createChooser(send, null);
                open = true;
                a.startActivityForResult(chooser, REQUEST);
            } catch (Exception e) {
                end(NOT_SUPPORTED, String.valueOf(e.getMessage()));
            }
        });
    }

    private static void listen(Context c, String action) {
        if (listening) return;
        listening = true;
        BroadcastReceiver r = new BroadcastReceiver() {
            @SuppressWarnings("deprecation")
            @Override public void onReceive(Context context, Intent intent) {
                ComponentName n = intent.getParcelableExtra(Intent.EXTRA_CHOSEN_COMPONENT);
                end(OK, n != null ? n.getPackageName() : "");
            }
        };
        if (Build.VERSION.SDK_INT >= 33) c.registerReceiver(r, new IntentFilter(action), Context.RECEIVER_NOT_EXPORTED);
        else c.registerReceiver(r, new IntentFilter(action));
    }

    /** The menu is closed. If an app was chosen, the receiver hears of it within moments. */
    public static void result(int request) {
        if (request != REQUEST || !open) return;
        new Handler(Looper.getMainLooper()).postDelayed(() -> {
            if (Build.VERSION.SDK_INT >= 22) end(CANCELLED, "the player closed the share menu");
            else end(OK, "");
        }, 700);
    }

    private static void end(int error, String message) {
        if (!open && error == CANCELLED) return;
        open = false;
        done(error, message);
    }
}
