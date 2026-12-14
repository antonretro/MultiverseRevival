package com.antonretro.multiverse;

import android.content.ContentResolver;
import android.content.ContentValues;
import android.content.Context;
import android.net.Uri;
import android.os.Build;
import android.provider.MediaStore;

import org.libsdl.app.SDL;

import java.io.FileInputStream;
import java.io.InputStream;
import java.io.OutputStream;

// Bug reports on Android (review of the Beta 6.5 Discord fix): Android/data/<app>/files is out of reach on Android 11+ (file
// managers and Discord's file picker cannot open it), so the report button seemed to do nothing. The zip is copied into the
// shared Downloads collection (Download/MultiverseRevival), which needs no permission from Android 10 (API 29) on and which
// every file manager and the Discord picker can see. Called from game/screens/BugReport.cpp over JNI.
public final class ReportBridge {
    private ReportBridge() {}

    // Returns the place the player can find it ("Download/MultiverseRevival/<name>"), or null when it could not be copied
    // (Android 9 and older: the app folder is reachable there, BugReport.cpp keeps it).
    public static String saveToDownloads(String srcPath, String name) {
        if (Build.VERSION.SDK_INT < 29) return null;
        Context ctx = SDL.getContext();
        if (ctx == null) return null;
        ContentResolver cr = ctx.getContentResolver();
        ContentValues v = new ContentValues();
        v.put(MediaStore.MediaColumns.DISPLAY_NAME, name);
        v.put(MediaStore.MediaColumns.MIME_TYPE, "application/zip");
        v.put(MediaStore.MediaColumns.RELATIVE_PATH, "Download/MultiverseRevival");
        v.put(MediaStore.MediaColumns.IS_PENDING, 1);
        Uri uri = null;
        try {
            uri = cr.insert(MediaStore.Downloads.EXTERNAL_CONTENT_URI, v);
            if (uri == null) return null;
            try (InputStream in = new FileInputStream(srcPath); OutputStream out = cr.openOutputStream(uri)) {
                if (out == null) throw new java.io.IOException("no output stream");
                byte[] buf = new byte[64 * 1024];
                int n;
                while ((n = in.read(buf)) > 0) out.write(buf, 0, n);
            }
            ContentValues done = new ContentValues();
            done.put(MediaStore.MediaColumns.IS_PENDING, 0);
            cr.update(uri, done, null, null);
            return "Download/MultiverseRevival/" + name;
        } catch (Exception e) {
            if (uri != null) {
                try { cr.delete(uri, null, null); } catch (Exception ignored) {}
            }
            return null;
        }
    }
}
