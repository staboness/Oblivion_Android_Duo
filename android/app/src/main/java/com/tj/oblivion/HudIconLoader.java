package com.tj.oblivion;

import android.graphics.Bitmap;
import android.util.Base64;
import android.util.LruCache;
import java.io.BufferedInputStream;
import java.io.ByteArrayInputStream;
import java.io.ByteArrayOutputStream;
import java.io.DataInputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.IOException;
import java.io.RandomAccessFile;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.charset.StandardCharsets;
import java.util.Arrays;
import java.util.Comparator;
import java.util.HashMap;
import java.util.Locale;
import java.util.Map;
import java.util.concurrent.ConcurrentHashMap;
import java.util.concurrent.ExecutionException;
import java.util.concurrent.FutureTask;
import java.util.zip.InflaterInputStream;
import java.util.function.IntFunction;

/** Shared by the HUD worker and WebView's background resource requests. */
final class HudIconLoader {
    private static final int MAX_DDS_SIZE = 8 * 1024 * 1024;
    private static final byte[] MISSING = new byte[0];
    private final File data;
    private final ConcurrentHashMap<String, FutureTask<byte[]>> loading = new ConcurrentHashMap<>();
    private final LruCache<String, byte[]> cache = new LruCache<String, byte[]>(2 * 1024 * 1024) {
        @Override protected int sizeOf(String key, byte[] png) { return 2 * key.length() + png.length + 64; }
    };
    // Separate budget for large textures: a map must not evict equipment icons.
    private final LruCache<String, byte[]> largeTextures = new LruCache<String, byte[]>(16 * 1024 * 1024) {
        @Override protected int sizeOf(String key, byte[] png) { return 2 * key.length() + png.length + 64; }
    };
    private final Object localMapLock = new Object();
    private int localMapRevision;
    private volatile byte[] localMapPng;
    private File textures;
    private Map<String, BsaEntry> archiveIndex;

    HudIconLoader(File gameFolder) {
        data = findChild(gameFolder, "Data");
    }

    void trimMemory(int level) {
        // Do not wait on a worker encoding a map while the UI is under pressure.
        if (level < android.content.ComponentCallbacks2.TRIM_MEMORY_RUNNING_LOW) return;
        largeTextures.evictAll();
        localMapPng = null;
        if (level >= android.content.ComponentCallbacks2.TRIM_MEMORY_RUNNING_CRITICAL) cache.evictAll();
        else cache.trimToSize(cache.maxSize() / 2);
    }

    String load(String path) {
        byte[] png = loadPng(path);
        return png.length == 0 ? "" : "data:image/png;base64," + Base64.encodeToString(png, Base64.NO_WRAP);
    }

    byte[] loadPng(String path) {
        String key = texturePath(path);
        if (key.isEmpty() || data == null || Thread.currentThread().isInterrupted()) return MISSING;
        byte[] cached = cache.get(key);
        if (cached == null) cached = largeTextures.get(key);
        if (cached != null) return cached;
        // A visible row and its prefetch may race. Only decode that path once.
        FutureTask<byte[]> task = loading.computeIfAbsent(key, k -> new FutureTask<>(() -> {
            // A worker might have finished after the initial cache lookup.
            byte[] recent = cache.get(k);
            if (recent == null) recent = largeTextures.get(k);
            return recent == null ? decode(k) : recent;
        }));
        task.run();
        try {
            return task.get();
        } catch (InterruptedException interrupted) {
            Thread.currentThread().interrupt();
            return MISSING;
        } catch (ExecutionException failed) {
            if (failed.getCause() instanceof Error) throw (Error) failed.getCause();
            throw new IllegalStateException("Could not decode " + key, failed.getCause());
        } finally {
            if (task.isDone()) loading.remove(key, task);
        }
    }

    private byte[] decode(String key) {
        byte[] icon = MISSING;
        try {
            byte[] dds = readDds(key);
            int[] decoded = dds == null ? null : decodeDds(dds);
            if (decoded != null) {
                byte[] png = encodePng(decoded);
                if (png != null) icon = png;
            }
        } catch (IOException ignored) {
            // Optional icons can be missing or supplied by unsupported mod archives.
            return MISSING;
        }
        // A world map must never evict the entire icon set.
        if (icon.length <= 512 * 1024) cache.put(key, icon);
        else largeTextures.put(key, icon);
        return icon;
    }

    byte[] loadLocalMap(int revision, IntFunction<int[]> read) {
        synchronized (localMapLock) {
            byte[] cached = localMapPng;
            if (localMapRevision == revision && cached != null) return cached;
            int[] pixels = read.apply(revision);
            byte[] png = pixels == null ? null : encodePng(pixels);
            if (png != null) {
                localMapRevision = revision;
                localMapPng = png;
            }
            return png;
        }
    }

    static byte[] encodePng(int[] pixels) {
        Bitmap bitmap = Bitmap.createBitmap(pixels, 2, pixels[0], pixels[0], pixels[1], Bitmap.Config.ARGB_8888);
        try {
            ByteArrayOutputStream output = new ByteArrayOutputStream();
            return bitmap.compress(Bitmap.CompressFormat.PNG, 100, output) ? output.toByteArray() : null;
        } finally {
            bitmap.recycle();
        }
    }

    private byte[] readDds(String path) throws IOException {
        prepare();
        File loose = textures;
        if (loose != null) {
            for (String part : path.substring("textures/".length()).split("/")) {
                loose = findChild(loose, part);
                if (loose == null) break;
            }
        }
        if (loose != null && loose.isFile() && loose.length() <= MAX_DDS_SIZE
                && loose.getCanonicalPath().startsWith(data.getCanonicalPath() + File.separator)) {
            try (RandomAccessFile file = new RandomAccessFile(loose, "r")) {
                byte[] bytes = new byte[(int) file.length()];
                file.readFully(bytes);
                return bytes;
            }
        }
        BsaEntry entry = archiveIndex.get(path);
        if (entry == null && path.startsWith("textures/menus/")) {
            entry = archiveIndex.get("textures/menus80/" + path.substring("textures/menus/".length()));
        }
        return entry == null ? null : entry.read();
    }

    // Build the index once during game startup. Never hold this lock while
    // decompressing textures or encoding PNGs, especially the world map.
    synchronized void prepare() {
        if (archiveIndex != null || data == null) return;
        textures = findChild(data, "Textures");
        archiveIndex = new HashMap<>();
        File[] archives = data.listFiles(file -> file.getName().toLowerCase(Locale.ROOT).endsWith(".bsa"));
        if (archives == null) return;
        Arrays.sort(archives, Comparator.comparing(File::getName, String.CASE_INSENSITIVE_ORDER));
        for (File archive : archives) {
            if (Thread.currentThread().isInterrupted()) return;
            try {
                indexArchive(archive);
            } catch (IOException ignored) {
                // Other archives and loose textures can still provide icons.
            }
        }
    }

    private void indexArchive(File archive) throws IOException {
        // BSA metadata is sequential. Avoid a storage call for each field
        // in every file record, particularly on Android's emulated SD card.
        try (DataInputStream file = new DataInputStream(new BufferedInputStream(new FileInputStream(archive), 64 * 1024))) {
            if (file.readInt() != 0x42534100 || readInt(file) != 103) return;
            long records = Integer.toUnsignedLong(readInt(file));
            int flags = readInt(file);
            int folderCount = readInt(file);
            int fileCount = readInt(file);
            readInt(file); // Folder-name length.
            int nameBytes = readInt(file);
            int fileTypes = readInt(file);
            if ((flags & 3) != 3 || (fileTypes & 2) == 0 || folderCount < 0 || folderCount > 16_384
                    || fileCount < 0 || fileCount > 250_000 || nameBytes < 0 || nameBytes > 16 * 1024 * 1024) return;

            // Version 103 stores folder blocks in the same order as the records.
            if (records < 36 || records > Integer.MAX_VALUE || file.skipBytes((int) records - 36) != records - 36) return;
            ByteBuffer recordsTable = readRecords(file, folderCount);
            BsaEntry[] entries = new BsaEntry[fileCount];
            String[] folders = new String[fileCount];
            int cursor = 0;
            for (int i = 0; i < folderCount; i++) {
                int count = recordsTable.getInt(i * 16 + 8);
                if (Thread.currentThread().isInterrupted() || count < 0 || count > fileCount - cursor) return;
                byte[] folderBytes = new byte[file.readUnsignedByte()];
                file.readFully(folderBytes);
                int length = folderBytes.length;
                if (length > 0 && folderBytes[length - 1] == 0) length--;
                String folder = cleanPath(new String(folderBytes, 0, length, StandardCharsets.ISO_8859_1));
                ByteBuffer files = readRecords(file, count);
                if (!folder.startsWith("textures/")) {
                    cursor += count;
                    continue;
                }
                for (int j = 0; j < count; j++, cursor++) {
                    int size = files.getInt(j * 16 + 8);
                    long offset = Integer.toUnsignedLong(files.getInt(j * 16 + 12));
                    boolean compressed = ((flags & 4) != 0) ^ ((size & 0x40000000) != 0);
                    int bytes = size & 0x3FFFFFFF;
                    if (bytes <= MAX_DDS_SIZE) {
                        folders[cursor] = folder;
                        entries[cursor] = new BsaEntry(archive, offset, bytes, compressed);
                    }
                }
            }
            if (cursor != fileCount) return;
            byte[] names = new byte[nameBytes];
            file.readFully(names);
            int start = 0;
            for (int i = 0; i < fileCount && start < names.length; i++) {
                int end = start;
                while (end < names.length && names[end] != 0) end++;
                if (entries[i] != null) {
                    String name = new String(names, start, end - start, StandardCharsets.ISO_8859_1);
                    // The folder is already canonical. Avoid splitting the
                    // same path for every single texture in the archive.
                    name = name.toLowerCase(Locale.ROOT);
                    if (name.indexOf('/') >= 0 || name.indexOf('\\') >= 0) name = cleanPath(name);
                    if (name.endsWith(".dds")) archiveIndex.putIfAbsent(folders[i] + "/" + name, entries[i]);
                }
                start = end + 1;
            }
        }
    }

    private static ByteBuffer readRecords(DataInputStream file, int count) throws IOException {
        byte[] records = new byte[count * 16];
        file.readFully(records);
        return ByteBuffer.wrap(records).order(ByteOrder.LITTLE_ENDIAN);
    }

    private static int readInt(DataInputStream file) throws IOException {
        return Integer.reverseBytes(file.readInt());
    }

    private static File findChild(File dir, String name) {
        if (dir == null || !dir.isDirectory()) return null;
        File exact = new File(dir, name);
        if (exact.exists()) return exact;
        File[] children = dir.listFiles(file -> file.getName().equalsIgnoreCase(name));
        return children == null || children.length == 0 ? null : children[0];
    }

    private static String cleanPath(String raw) {
        String path = raw.replace('\\', '/').toLowerCase(Locale.ROOT);
        if (path.isEmpty() || path.length() > 320 || path.startsWith("/") || path.indexOf(':') >= 0) return "";
        for (String part : path.split("/", -1)) {
            if (part.isEmpty() || part.equals(".") || part.equals("..")) return "";
        }
        return path;
    }

    private static String texturePath(String raw) {
        String path = cleanPath(raw);
        if (!path.endsWith(".dds")) return "";
        if (path.startsWith("data/")) path = path.substring(5);
        if (path.startsWith("textures/")) return path;
        if (path.startsWith("menus/") || path.startsWith("menus80/") || path.startsWith("menus50/")) {
            return "textures/" + path;
        }
        if (path.startsWith("icons/") || path.startsWith("map/")) return "textures/menus/" + path;
        return "textures/menus/icons/" + path;
    }

    private static final class BsaEntry {
        private final File archive;
        private final long offset;
        private final int length;
        private final boolean compressed;

        BsaEntry(File archive, long offset, int length, boolean compressed) {
            this.archive = archive;
            this.offset = offset;
            this.length = length;
            this.compressed = compressed;
        }

        byte[] read() throws IOException {
            try (RandomAccessFile file = new RandomAccessFile(archive, "r")) {
                if (offset > file.length() - length || length < 4) return null;
                file.seek(offset);
                byte[] packed = new byte[length];
                file.readFully(packed);
                if (!compressed) return packed;
                int decodedSize = ByteBuffer.wrap(packed).order(ByteOrder.LITTLE_ENDIAN).getInt();
                if (decodedSize < 128 || decodedSize > MAX_DDS_SIZE) return null;
                ByteArrayInputStream payload = new ByteArrayInputStream(packed, 4, length - 4);
                try (DataInputStream inflate = new DataInputStream(new InflaterInputStream(payload))) {
                    byte[] bytes = new byte[decodedSize];
                    inflate.readFully(bytes);
                    return bytes;
                }
            }
        }
    }

    private static native int[] decodeDds(byte[] encoded);
}
