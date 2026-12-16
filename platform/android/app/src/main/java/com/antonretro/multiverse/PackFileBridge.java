package com.antonretro.multiverse;

import android.content.ContentResolver;
import android.content.Context;
import android.content.Intent;
import android.database.Cursor;
import android.net.Uri;
import android.provider.OpenableColumns;

import java.io.File;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.io.OutputStream;
import java.util.ArrayDeque;

// Opening a .mvrpack theme pack on Android (Beta 7, plan step 3b): "Open with Multiverse Revival" from Files, Downloads or
// Discord hands the game a content:// Uri. The game (C++) only reads real files, so the stream is copied into the app's
// cache (cache/incoming/<name>.mvrpack) and the C++ side installs that copy with packs::installPackFile, which does every
// check (size, footer, entry paths, id) and then removes the copy. Nothing here trusts the file: it only copies bytes,
// capped at the same 1 GiB as the C++ check.
//   - Cold start: MultiverseActivity.getArguments() (SDL's thread) copies it and passes the path as main()'s argument,
//     so the pack is installed before the packs mount (in use at once).
//   - Already running (singleInstance: onNewIntent): the Uri is queued; AppContext polls takeIncomingPack() once a second.
public final class PackFileBridge {
    private PackFileBridge() {}

    static final long MAX_BYTES = 1L << 30;  // game/packs/ThemePack.h kMaxPackFileBytes
    private static final ArrayDeque<Uri> pending = new ArrayDeque<>();

    // The file the intent carries (VIEW: its data; SEND: EXTRA_STREAM), or null.
    static Uri uriOf(Intent intent) {
        if (intent == null) return null;
        if (Intent.ACTION_VIEW.equals(intent.getAction())) return intent.getData();
        if (Intent.ACTION_SEND.equals(intent.getAction())) {
            Object s = intent.getParcelableExtra(Intent.EXTRA_STREAM);
            return s instanceof Uri ? (Uri) s : null;
        }
        return null;
    }

    static synchronized void enqueue(Uri uri) {
        if (uri != null) pending.add(uri);
    }

    // Called from C++ (AppContext, SDL's thread): the next queued file copied into the cache, or null when none.
    public static String takeIncomingPack() {
        Uri uri;
        synchronized (PackFileBridge.class) {
            uri = pending.poll();
        }
        if (uri == null) return null;
        Context ctx = org.libsdl.app.SDL.getContext();
        return ctx == null ? null : copyToCache(ctx, uri);
    }

    // A plain file name: letters, digits and " ._+-" only, ending in .mvrpack (the C++ side keys on that extension).
    static String safeName(String name) {
        StringBuilder b = new StringBuilder();
        if (name != null)
            for (char c : name.toCharArray())
                if (Character.isLetterOrDigit(c) && c < 128 || c == ' ' || c == '.' || c == '_' || c == '+' || c == '-') b.append(c);
        String s = b.toString().trim();
        while (s.startsWith(".")) s = s.substring(1);
        if (s.isEmpty()) s = "pack";
        if (s.length() > 80) s = s.substring(0, 80);
        if (!s.toLowerCase(java.util.Locale.ROOT).endsWith(".mvrpack")) s += ".mvrpack";
        return s;
    }

    static String displayName(ContentResolver cr, Uri uri) {
        if ("file".equals(uri.getScheme())) return uri.getLastPathSegment();
        try (Cursor c = cr.query(uri, new String[] { OpenableColumns.DISPLAY_NAME }, null, null, null)) {
            if (c != null && c.moveToFirst() && !c.isNull(0)) return c.getString(0);
        } catch (Exception ignored) {
        }
        return uri.getLastPathSegment();
    }

    // Copies the stream to cache/incoming/<name> (through .part); the path, or null when it could not be read / is too big.
    static String copyToCache(Context ctx, Uri uri) {
        ContentResolver cr = ctx.getContentResolver();
        File dir = new File(ctx.getCacheDir(), "incoming");
        if (!dir.isDirectory() && !dir.mkdirs()) return null;
        File out = new File(dir, safeName(displayName(cr, uri)));
        File part = new File(dir, out.getName() + ".part");
        long total = 0;
        try (InputStream in = cr.openInputStream(uri); OutputStream os = new FileOutputStream(part)) {
            if (in == null) return null;
            byte[] buf = new byte[1 << 16];
            for (int n; (n = in.read(buf)) > 0; ) {
                total += n;
                if (total > MAX_BYTES) throw new java.io.IOException("too big");
                os.write(buf, 0, n);
            }
        } catch (Exception e) {
            part.delete();  // our own half copy in the app cache
            return null;
        }
        if (out.exists()) out.delete();  // an older copy of ours in the app cache
        return part.renameTo(out) ? out.getAbsolutePath() : null;
    }
}
