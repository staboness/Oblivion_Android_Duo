package com.tj.oblivion;

import android.content.res.AssetManager;
import android.net.Uri;
import android.util.Log;
import android.webkit.MimeTypeMap;
import android.webkit.WebResourceResponse;
import java.io.ByteArrayInputStream;
import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.io.File;
import java.util.zip.ZipFile;
import java.io.InputStream;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.Collections;
import java.util.HashMap;
import java.util.HashSet;
import java.util.List;
import java.util.Map;
import java.util.Set;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;
import org.json.JSONException;
import org.json.JSONObject;

final class ObuiPack {
    private static final String HOST = "obui.invalid";
    static final String PAGE = "https://" + HOST + "/index.html";
    private static final int MAX_BYTES = 16 * 1024 * 1024;
    private static final int MAX_FILES = 256;
    private static final Map<String, String> RESPONSE_HEADERS;

    static {
        Map<String, String> headers = new HashMap<>();
        headers.put("Cache-Control", "no-store");
        headers.put("Content-Security-Policy", "default-src 'none'; script-src 'self'; style-src 'self'; "
                + "img-src 'self' data:; font-src 'self'");
        RESPONSE_HEADERS = Collections.unmodifiableMap(headers);
    }

    final File source;
    final String id;
    final String name;
    final ObuiAppearance appearance;
    private final Map<String, byte[]> files;

    private ObuiPack(String id, String name, Map<String, byte[]> files, File source) {
        this.source = source;
        this.id = id;
        this.name = name;
        this.files = Collections.unmodifiableMap(files);
        appearance = new ObuiAppearance(this.files);
    }

    static List<ObuiPack> bundled(AssetManager assets) throws IOException {
        List<ObuiPack> packs = new ArrayList<>();
        ObuiPack defaultPack = read(assets.open("obui/default.obui"));
        packs.add(defaultPack);
        Set<String> ids = new HashSet<>();
        ids.add(defaultPack.id);
        String[] files = assets.list("obui");
        if (files == null) return Collections.unmodifiableList(packs);
        for (String file : files) {
            if (file.equals("default.obui") || !file.endsWith(".obui")) continue;
            try {
                ObuiPack pack = read(assets.open("obui/" + file));
                if (!ids.add(pack.id)) throw new IOException("Duplicate OBUI ID: " + pack.id);
                packs.add(pack);
            } catch (IOException e) {
                Log.w("ObuiPack", "Could not open " + file, e);
            }
        }
        return Collections.unmodifiableList(packs);
    }

    // Keep resources in memory so zip paths are never used as filesystem paths.
    static ObuiPack read(InputStream source) throws IOException {
        Map<String, byte[]> files = new HashMap<>();
        byte[] buffer = new byte[8192];
        int total = 0;
        try (ZipInputStream zip = new ZipInputStream(source)) {
            for (ZipEntry entry; (entry = zip.getNextEntry()) != null; ) {
                if (entry.isDirectory()) continue;
                String name = entry.getName();
                if (files.size() >= MAX_FILES || files.containsKey(name) || !validPath(name)) {
                    throw new IOException("Invalid OBUI file: " + name);
                }
                ByteArrayOutputStream bytes = new ByteArrayOutputStream();
                for (int count; (count = zip.read(buffer)) != -1; ) {
                    total += count;
                    if (total > MAX_BYTES) throw new IOException("OBUI archive exceeds 16 MiB");
                    bytes.write(buffer, 0, count);
                }
                files.put(name, bytes.toByteArray());
            }
        }

        byte[] manifest = files.get("manifest.json");
        if (manifest == null || !files.containsKey("index.html") || !files.containsKey("theme.css")) {
            throw new IOException("Incomplete OBUI archive");
        }
        return metadata(manifest, files, null);
    }

    // Only read metadata in the picker. Inflate the chosen package once at use.
    static ObuiPack describe(File file) throws IOException {
        try (ZipFile zip = new ZipFile(file)) {
            long total = 0;
            Set<String> paths = new HashSet<>();
            for (java.util.Enumeration<? extends ZipEntry> it = zip.entries(); it.hasMoreElements();) {
                ZipEntry entry = it.nextElement();
                if (entry.isDirectory()) continue;
                long bytes = entry.getSize();
                if (bytes < 0 || bytes > MAX_BYTES || (total += bytes) > MAX_BYTES
                        || !validPath(entry.getName()) || !paths.add(entry.getName()) || paths.size() > MAX_FILES)
                    throw new IOException("Invalid OBUI entry");
            }
            ZipEntry entry = zip.getEntry("manifest.json");
            if (entry == null || entry.getSize() > 65536 || !paths.contains("index.html") || !paths.contains("theme.css"))
                throw new IOException("Incomplete OBUI package");
            byte[] bytes = new byte[(int) entry.getSize()];
            try (java.io.DataInputStream stream = new java.io.DataInputStream(zip.getInputStream(entry))) {
                stream.readFully(bytes);
            }
            return metadata(bytes, Collections.emptyMap(), file);
        }
    }

    private static ObuiPack metadata(byte[] manifest, Map<String, byte[]> files, File source) throws IOException {
        try {
            JSONObject metadata = new JSONObject(new String(manifest, StandardCharsets.UTF_8));
            if (metadata.getInt("formatVersion") != 1) throw new IOException("Unsupported OBUI version");
            String id = metadata.getString("id");
            String name = metadata.getString("name").trim();
            if (!id.matches("[a-z0-9][a-z0-9_-]*") || name.isEmpty()) {
                throw new IOException("Invalid OBUI theme: " + id);
            }
            return new ObuiPack(id, name, files, source);
        } catch (JSONException e) {
            throw new IOException("Invalid OBUI manifest", e);
        }
    }

    private static boolean validPath(String name) {
        if (!name.matches("[a-zA-Z0-9._-]+(/[a-zA-Z0-9._-]+)*")) return false;
        for (String part : name.split("/")) if (part.equals(".") || part.equals("..")) return false;
        return true;
    }

    static ObuiPack select(List<ObuiPack> packs, String id) {
        String wanted = "dark-parchment".equals(id) ? "dark" : id;
        for (ObuiPack pack : packs) if (pack.id.equals(wanted)) return pack;
        return packs.get(0);
    }

    WebResourceResponse intercept(Uri uri) {
        String path = uri.getPath();
        if ("https".equals(uri.getScheme()) && HOST.equals(uri.getHost()) && uri.getPort() == -1
                && path != null && path.startsWith("/")) {
            String name = path.substring(1);
            byte[] data = files.get(name);
            if (data != null) {
                String extension = name.substring(name.lastIndexOf('.') + 1);
                String mime = MimeTypeMap.getSingleton().getMimeTypeFromExtension(extension);
                return new WebResourceResponse(mime != null ? mime : "application/octet-stream",
                        "UTF-8", 200, "OK", RESPONSE_HEADERS, new ByteArrayInputStream(data));
            }
        }
        return new WebResourceResponse("text/plain", "UTF-8", 404, "Not Found", RESPONSE_HEADERS, null);
    }
}
