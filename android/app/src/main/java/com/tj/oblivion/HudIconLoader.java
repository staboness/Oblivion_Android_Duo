package com.tj.oblivion;

import android.graphics.Bitmap;
import android.util.Base64;
import android.util.LruCache;
import java.io.ByteArrayInputStream;
import java.io.ByteArrayOutputStream;
import java.io.DataInputStream;
import java.io.File;
import java.io.IOException;
import java.io.RandomAccessFile;
import java.nio.charset.StandardCharsets;
import java.util.Arrays;
import java.util.Comparator;
import java.util.HashMap;
import java.util.Locale;
import java.util.Map;
import java.util.zip.InflaterInputStream;

/** Reads the icons from the player's Data directory on the HUD worker. */
final class HudIconLoader {
    private static final int MAX_DDS_SIZE = 8 * 1024 * 1024;
    private final File data;
    private final LruCache<String, String> cache = new LruCache<String, String>(512 * 1024) {
        @Override protected int sizeOf(String key, String value) { return key.length() + value.length(); }
    };
    private Map<String, BsaEntry> archiveIndex;

    HudIconLoader(File gameFolder) {
        data = findChild(gameFolder, "Data");
    }

    synchronized String load(String path) {
        String key = texturePath(path);
        if (key.isEmpty() || data == null || Thread.currentThread().isInterrupted()) return "";
        String cached = cache.get(key);
        if (cached != null) return cached;
        String icon = "";
        try {
            byte[] dds = readDds(key);
            int[] decoded = dds == null ? null : decodeDds(dds);
            if (decoded != null) {
                Bitmap bitmap = Bitmap.createBitmap(decoded, 2, decoded[0], decoded[0], decoded[1], Bitmap.Config.ARGB_8888);
                try (ByteArrayOutputStream png = new ByteArrayOutputStream()) {
                    if (bitmap.compress(Bitmap.CompressFormat.PNG, 100, png)) {
                        icon = "data:image/png;base64," + Base64.encodeToString(png.toByteArray(), Base64.NO_WRAP);
                    }
                } finally {
                    bitmap.recycle();
                }
            }
        } catch (IOException ignored) {
            // Optional icons can be missing or supplied by unsupported mod archives.
        }
        cache.put(key, icon);
        return icon;
    }

    private byte[] readDds(String path) throws IOException {
        File loose = data;
        for (String part : path.split("/")) {
            loose = findChild(loose, part);
            if (loose == null) break;
        }
        if (loose != null && loose.isFile() && loose.length() <= MAX_DDS_SIZE
                && loose.getCanonicalPath().startsWith(data.getCanonicalPath() + File.separator)) {
            try (RandomAccessFile file = new RandomAccessFile(loose, "r")) {
                byte[] bytes = new byte[(int) file.length()];
                file.readFully(bytes);
                return bytes;
            }
        }
        if (archiveIndex == null) indexArchives();
        BsaEntry entry = archiveIndex.get(path);
        if (entry == null && path.startsWith("textures/menus/")) {
            entry = archiveIndex.get("textures/menus80/" + path.substring("textures/menus/".length()));
        }
        return entry == null ? null : entry.read();
    }

    private void indexArchives() {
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
        try (RandomAccessFile file = new RandomAccessFile(archive, "r")) {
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
            file.seek(records);
            int[] counts = new int[folderCount];
            for (int i = 0; i < folderCount; i++) {
                file.readLong(); // Hash.
                counts[i] = readInt(file);
                readInt(file); // Offset to folder block.
            }
            BsaEntry[] entries = new BsaEntry[fileCount];
            String[] folders = new String[fileCount];
            int cursor = 0;
            for (int count : counts) {
                if (Thread.currentThread().isInterrupted() || count < 0 || count > fileCount - cursor) return;
                byte[] folderBytes = new byte[file.readUnsignedByte()];
                file.readFully(folderBytes);
                int length = folderBytes.length;
                if (length > 0 && folderBytes[length - 1] == 0) length--;
                String folder = cleanPath(new String(folderBytes, 0, length, StandardCharsets.ISO_8859_1));
                for (int j = 0; j < count; j++, cursor++) {
                    file.readLong(); // Hash.
                    int size = readInt(file);
                    long offset = Integer.toUnsignedLong(readInt(file));
                    boolean compressed = ((flags & 4) != 0) ^ ((size & 0x40000000) != 0);
                    int bytes = size & 0x3FFFFFFF;
                    if (folder.startsWith("textures/") && bytes <= MAX_DDS_SIZE) {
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
                    String key = cleanPath(folders[i] + "/" + name);
                    if (key.endsWith(".dds")) archiveIndex.putIfAbsent(key, entries[i]);
                }
                start = end + 1;
            }
        }
    }

    private static int readInt(RandomAccessFile file) throws IOException {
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
                if (!compressed) {
                    byte[] pixels = new byte[length];
                    file.readFully(pixels);
                    return pixels;
                }
                int decodedSize = readInt(file);
                if (decodedSize < 128 || decodedSize > MAX_DDS_SIZE) return null;
                byte[] packed = new byte[length - 4];
                file.readFully(packed);
                try (DataInputStream inflate = new DataInputStream(new InflaterInputStream(new ByteArrayInputStream(packed)))) {
                    byte[] bytes = new byte[decodedSize];
                    inflate.readFully(bytes);
                    return bytes;
                }
            }
        }
    }

    private static native int[] decodeDds(byte[] encoded);
}
