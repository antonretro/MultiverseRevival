package com.antonretro.multiverse;

import java.io.ByteArrayOutputStream;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.nio.charset.StandardCharsets;

/**
 * One blocking HTTP(S) request for the game's online code (engine/net/HttpAndroid.cpp calls request() over JNI from a worker thread).
 * Uses the system certificate store, so https works without bundling anything. Needs the INTERNET permission (AndroidManifest.xml).
 *
 * Returns a byte array: the first 4 bytes are the HTTP status (big endian, 0 = no answer), then the body, or for status 0 a short
 * UTF-8 error text.
 */
public final class HttpBridge {
    private static final int MAX_BODY = 8 * 1024 * 1024;

    private HttpBridge() {}

    private static byte[] pack(int status, byte[] body, int len) {
        byte[] out = new byte[4 + len];
        out[0] = (byte) (status >>> 24);
        out[1] = (byte) (status >>> 16);
        out[2] = (byte) (status >>> 8);
        out[3] = (byte) status;
        System.arraycopy(body, 0, out, 4, len);
        return out;
    }

    private static byte[] fail(String why) {
        byte[] t = (why == null ? "error" : why).getBytes(StandardCharsets.UTF_8);
        return pack(0, t, t.length);
    }

    /** headers: name, value, name, value, ... */
    public static byte[] request(String method, String url, byte[] body, String[] headers, int timeoutMs) {
        HttpURLConnection c = null;
        try {
            URL u = new URL(url);
            String proto = u.getProtocol();
            if (!"http".equals(proto) && !"https".equals(proto)) return fail("bad URL");
            c = (HttpURLConnection) u.openConnection();
            c.setConnectTimeout(timeoutMs);
            c.setReadTimeout(timeoutMs);
            c.setInstanceFollowRedirects(true);
            c.setUseCaches(false);
            c.setRequestMethod(method);
            c.setRequestProperty("User-Agent", "MultiverseRevival/1.0");
            c.setRequestProperty("Connection", "close");
            if (headers != null) {
                for (int i = 0; i + 1 < headers.length; i += 2) {
                    String k = headers[i], v = headers[i + 1];
                    if (k.indexOf('\r') >= 0 || k.indexOf('\n') >= 0 || v.indexOf('\r') >= 0 || v.indexOf('\n') >= 0) continue;
                    c.setRequestProperty(k, v);
                }
            }
            if (body != null && body.length > 0) {
                c.setDoOutput(true);
                c.setFixedLengthStreamingMode(body.length);
                try (OutputStream o = c.getOutputStream()) {
                    o.write(body);
                }
            }
            int status = c.getResponseCode();
            InputStream in = status >= 400 ? c.getErrorStream() : c.getInputStream();
            ByteArrayOutputStream buf = new ByteArrayOutputStream();
            if (in != null) {
                try (InputStream i = in) {
                    byte[] chunk = new byte[8192];
                    int n;
                    while ((n = i.read(chunk)) > 0) {
                        if (buf.size() + n > MAX_BODY) return fail("reply too big");
                        buf.write(chunk, 0, n);
                    }
                }
            }
            byte[] bytes = buf.toByteArray();
            return pack(status, bytes, bytes.length);
        } catch (Throwable t) {
            return fail(t.getClass().getSimpleName() + (t.getMessage() == null ? "" : ": " + t.getMessage()));
        } finally {
            if (c != null) c.disconnect();
        }
    }
}
