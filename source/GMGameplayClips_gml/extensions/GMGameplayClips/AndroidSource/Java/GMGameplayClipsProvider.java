package com.gamemaker.gameplayclips;

import android.content.ContentProvider;
import android.content.ContentValues;
import android.content.Context;
import android.database.Cursor;
import android.database.MatrixCursor;
import android.net.Uri;
import android.os.ParcelFileDescriptor;
import android.provider.OpenableColumns;

import java.io.File;
import java.io.FileNotFoundException;
import java.io.IOException;

/**
 * Lets the app that the player chose read the clip, and only that: the provider is not exported, Android gives a right for one address at a time,
 * only .mp4 files inside the game's own folders are served, and nothing can be written.
 */
public class GMGameplayClipsProvider extends ContentProvider {
    private static File[] roots(Context c) { return new File[] { c.getFilesDir(), c.getCacheDir(), c.getExternalFilesDir(null) }; }

    private static boolean allowed(Context c, File f) throws IOException {
        String path = f.getCanonicalPath();
        if (!path.endsWith(".mp4") || !f.isFile()) return false;
        for (File r : roots(c)) if (r != null && path.startsWith(r.getCanonicalPath() + File.separator)) return true;
        return false;
    }

    static Uri uriFor(Context c, File f) throws IOException {
        File real = f.getCanonicalFile();
        if (!allowed(c, real)) return null;
        // the whole path as one part, the name last: other apps show the name
        return new Uri.Builder().scheme("content").authority(c.getPackageName() + ".gmgameplayclips").appendPath(real.getParent()).appendPath(real.getName()).build();
    }

    private File file(Uri uri) throws FileNotFoundException {
        Context c = getContext();
        try {
            if (c != null && uri.getPathSegments().size() == 2) {
                File f = new File(uri.getPathSegments().get(0), uri.getPathSegments().get(1)).getCanonicalFile();
                if (allowed(c, f)) return f;
            }
        } catch (IOException e) { /* below */ }
        throw new FileNotFoundException("no such clip");
    }

    @Override public boolean onCreate() { return true; }
    @Override public String getType(Uri uri) { return "video/mp4"; }

    @Override
    public ParcelFileDescriptor openFile(Uri uri, String mode) throws FileNotFoundException {
        if (!"r".equals(mode)) throw new SecurityException("clips can only be read");
        return ParcelFileDescriptor.open(file(uri), ParcelFileDescriptor.MODE_READ_ONLY);
    }

    @Override
    public Cursor query(Uri uri, String[] projection, String selection, String[] args, String order) {
        File f;
        try { f = file(uri); } catch (FileNotFoundException e) { return null; }
        String[] names = projection != null ? projection : new String[] { OpenableColumns.DISPLAY_NAME, OpenableColumns.SIZE };
        Object[] row = new Object[names.length];
        for (int i = 0; i < names.length; i++) {
            if (OpenableColumns.DISPLAY_NAME.equals(names[i])) row[i] = f.getName();
            else if (OpenableColumns.SIZE.equals(names[i])) row[i] = f.length();
        }
        MatrixCursor c = new MatrixCursor(names, 1);
        c.addRow(row);
        return c;
    }

    @Override public Uri insert(Uri uri, ContentValues values) { throw new UnsupportedOperationException(); }
    @Override public int delete(Uri uri, String selection, String[] args) { throw new UnsupportedOperationException(); }
    @Override public int update(Uri uri, ContentValues values, String selection, String[] args) { throw new UnsupportedOperationException(); }
}
