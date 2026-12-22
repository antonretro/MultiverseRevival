package com.antonretro.multiverse;

import android.app.Activity;
import android.content.ActivityNotFoundException;
import android.content.ClipData;
import android.content.ContentResolver;
import android.content.Intent;
import android.database.Cursor;
import android.net.Uri;
import android.provider.OpenableColumns;
import android.widget.Toast;

import java.io.File;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.io.OutputStream;
import java.util.ArrayList;
import java.util.List;

// The system file picker for every Import button (#78, engine/platform/FileDialog.cpp). The picker gives content:// links the
// game's file code cannot open, so each picked file is copied into the app's cache and the game gets ordinary paths. Needs no
// storage permission. open() and poll() come from the game thread, onResult() from the UI thread.
public final class FilePickBridge {
    static final int REQUEST = 4143;
    private static final long MAX_BYTES = 256L * 1024 * 1024;
    private static final int MAX_FILES = 200;

    private static String[] result;  // null = still waiting, empty = nothing picked
    private static boolean busy;

    private FilePickBridge() {}

    public static synchronized boolean open(final Activity a, final boolean multiple) {
        if (a == null || busy) return false;
        busy = true;
        result = null;
        a.runOnUiThread(new Runnable() {
            @Override
            public void run() {
                // OPEN_DOCUMENT shows every storage app; GET_CONTENT is the older picker some TV boxes have instead.
                for (String action : new String[] { Intent.ACTION_OPEN_DOCUMENT, Intent.ACTION_GET_CONTENT }) {
                    Intent i = new Intent(action);
                    i.addCategory(Intent.CATEGORY_OPENABLE);
                    i.setType("*/*");  // level files have no MIME type: the game checks the file names itself
                    i.putExtra(Intent.EXTRA_ALLOW_MULTIPLE, multiple);
                    // Android 7-9 leave the internal storage out of the list unless asked (a file copied over USB is there).
                    i.putExtra("android.content.extra.SHOW_ADVANCED", true);
                    try {
                        a.startActivityForResult(i, REQUEST);
                        // Seen on Android 7.1: a tap on a .zip opens it like a folder.
                        if (multiple) toast(a, "Hold a file to pick a .zip or several files");
                        return;
                    } catch (ActivityNotFoundException | SecurityException e) {
                        // try the next one
                    }
                }
                toast(a, "This device has no file picker. Install a file manager app and try again.");
                finish(new String[0]);
            }
        });
        return true;
    }

    // null while the picker is open or files are being copied.
    public static synchronized String[] poll() {
        if (result == null) return null;
        String[] r = result;
        result = null;
        busy = false;
        return r;
    }

    // The game stopped waiting (it is closing).
    public static synchronized void cancel() {
        busy = false;
        result = null;
    }

    private static synchronized void finish(String[] r) {
        if (busy) result = r;
    }

    static void onResult(final Activity a, int code, Intent data) {
        final List<Uri> uris = new ArrayList<>();
        if (code == Activity.RESULT_OK && data != null) {
            ClipData clip = data.getClipData();
            if (clip != null) {
                for (int i = 0; i < clip.getItemCount() && uris.size() < MAX_FILES; ++i)
                    if (clip.getItemAt(i).getUri() != null) uris.add(clip.getItemAt(i).getUri());
            } else if (data.getData() != null) {
                uris.add(data.getData());
            }
        }
        if (uris.isEmpty()) {
            finish(new String[0]);
            return;
        }
        // Off the UI thread: a file in cloud storage downloads while it is read.
        new Thread(new Runnable() {
            @Override
            public void run() {
                List<String> paths = new ArrayList<>();
                int failed = 0;
                try {
                    File root = new File(a.getCacheDir(), "picked");
                    clear(root);  // the last pick's copies
                    for (int i = 0; i < uris.size(); ++i) {
                        // One folder per file: two picked files may have the same name.
                        String p = copy(a.getContentResolver(), uris.get(i), new File(root, String.valueOf(i)));
                        if (p != null) paths.add(p);
                        else ++failed;
                    }
                } catch (RuntimeException e) {
                    ++failed;
                }
                if (failed > 0) toast(a, failed == 1 ? "One file could not be read." : failed + " files could not be read.");
                finish(paths.toArray(new String[0]));
            }
        }, "FilePick").start();
    }

    private static String copy(ContentResolver cr, Uri uri, File dir) {
        File out = null;
        try {
            if (!dir.isDirectory() && !dir.mkdirs()) return null;
            out = new File(dir, safeName(displayName(cr, uri)));
            long total = 0;
            try (InputStream in = cr.openInputStream(uri); OutputStream os = new FileOutputStream(out)) {
                if (in == null) throw new java.io.IOException("no input stream");
                byte[] buf = new byte[64 * 1024];
                int n;
                while ((n = in.read(buf)) > 0) {
                    total += n;
                    if (total > MAX_BYTES) throw new java.io.IOException("too big");
                    os.write(buf, 0, n);
                }
            }
            return out.getAbsolutePath();
        } catch (Exception e) {
            if (out != null) out.delete();
            return null;
        }
    }

    private static String displayName(ContentResolver cr, Uri uri) {
        try (Cursor c = cr.query(uri, new String[] { OpenableColumns.DISPLAY_NAME }, null, null, null)) {
            if (c != null && c.moveToFirst() && !c.isNull(0)) return c.getString(0);
        } catch (Exception ignored) {
            // some file managers answer no questions about the file: its link still ends with the name
        }
        String s = uri.getLastPathSegment();
        return s == null ? "" : s.substring(s.lastIndexOf('/') + 1);
    }

    // The name comes from another app: no folders in it, nothing hidden, and no emoji (JNI's UTF-8 spells those differently).
    private static String safeName(String name) {
        StringBuilder b = new StringBuilder();
        for (int i = 0; i < name.length(); ++i) {
            char c = name.charAt(i);
            b.append(c < 32 || Character.isSurrogate(c) || "\\/:*?\"<>|".indexOf(c) >= 0 ? '_' : c);
        }
        while (b.length() > 0 && b.charAt(0) == '.') b.deleteCharAt(0);
        String s = b.toString();
        if (s.length() > 80) s = s.substring(s.length() - 80);  // keeps the extension
        return s.isEmpty() ? "file" : s;
    }

    private static void clear(File f) {
        File[] kids = f.listFiles();
        if (kids != null) for (File k : kids) clear(k);
        f.delete();
    }

    private static void toast(final Activity a, final String text) {
        a.runOnUiThread(new Runnable() {
            @Override
            public void run() {
                Toast.makeText(a, text, Toast.LENGTH_LONG).show();
            }
        });
    }
}
