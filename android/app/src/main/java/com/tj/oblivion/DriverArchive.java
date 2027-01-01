package com.tj.oblivion;

import org.json.JSONException;
import org.json.JSONObject;

import java.io.*;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.security.MessageDigest;
import java.security.NoSuchAlgorithmException;
import java.util.*;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;

/** Only a flat meta.json and validated arm64 libraries reach private storage. */
final class DriverArchive {
    static final int MAX_LIBS = 32, META_LIMIT = 16384;
    static final long LIMIT = 192L * 1024 * 1024;
    final File directory;
    final String name, library, version, id;

    private DriverArchive(File dir, int api) throws IOException {
        directory = dir;
        id = dir.getName();
        File meta = new File(dir, "meta.json");
        require(meta.isFile() && meta.length() <= META_LIMIT);
        try {
            JSONObject json = new JSONObject(new String(Files.readAllBytes(meta.toPath()), StandardCharsets.UTF_8));
            require(json.optInt("schemaVersion", 1) == 1 && json.optInt("minApi", 0) <= api);
            name = json.getString("name").trim();
            library = json.getString("libraryName");
            version = json.optString("driverVersion", json.optString("packageVersion", "")).trim();
            require(!name.isEmpty() && name.length() <= 100 && version.length() <= 80
                    && !name.matches("(?s).*\\p{Cntrl}.*") && !version.matches("(?s).*\\p{Cntrl}.*"));
            require(isLibrary(library) && new File(dir, library).isFile());
        } catch (JSONException e) {
            throw new IOException("Invalid driver metadata", e);
        }
    }

    private static void require(boolean valid) throws IOException {
        if (!valid) throw new IOException("Invalid or incompatible Vulkan package");
    }

    private static boolean isLibrary(String name) {
        return name.matches("[a-zA-Z0-9_][a-zA-Z0-9._+-]{0,119}\\.so");
    }

    private static void validateElf(File file) throws IOException {
        byte[] h = new byte[64];
        try (DataInputStream in = new DataInputStream(new FileInputStream(file))) { in.readFully(h); }
        require(h[0] == 127 && h[1] == 'E' && h[2] == 'L' && h[3] == 'F'
                && h[4] == 2 && h[5] == 1 && h[6] == 1 && h[16] == 3 && h[17] == 0
                && (h[18] & 255) == 183 && h[19] == 0); // ELF64 LE, ET_DYN, AArch64
    }

    static DriverArchive install(File root, InputStream input, int api) throws IOException {
        require(root.isDirectory() || root.mkdirs() || root.isDirectory());
        File tmp = Files.createTempDirectory(root.toPath(), ".import-").toFile();
        try (ZipInputStream zip = new ZipInputStream(new BufferedInputStream(input))) {
            Set<String> entries = new HashSet<>();
            byte[] buf = new byte[65536];
            long remaining = LIMIT;
            int libs = 0;
            for (ZipEntry entry; (entry = zip.getNextEntry()) != null;) {
                String name = entry.getName();
                require(entries.size() < 64 && entries.add(name) && !name.contains("/")
                        && !name.contains("\\") && !entry.isDirectory());
                boolean meta = name.equals("meta.json");
                boolean lib = isLibrary(name);
                if (lib) require(++libs <= MAX_LIBS);
                File file = meta || lib ? new File(tmp, name) : null;
                long bytes = 0;
                try (OutputStream out = file == null ? null : new FileOutputStream(file)) {
                    for (int n; (n = zip.read(buf)) >= 0;) {
                        remaining -= n;
                        bytes += n;
                        require(remaining >= 0 && (!meta || bytes <= META_LIMIT));
                        if (out != null) out.write(buf, 0, n);
                    }
                }
                if (lib) validateElf(file);
                if (file != null) require(file.setReadOnly());
            }
            new DriverArchive(tmp, api);
            String hash = fingerprint(tmp);
            File destination = new File(root, hash);
            if (!destination.exists()) Files.move(tmp.toPath(), destination.toPath());
            else require(hash.equals(fingerprint(destination)));
            return new DriverArchive(destination, api);
        } finally {
            if (tmp.exists()) remove(tmp);
        }
    }

    // Hash each file and its name in canonical order. Recheck before any native load.
    private static String fingerprint(File dir) throws IOException {
        MessageDigest sha;
        try { sha = MessageDigest.getInstance("SHA-256"); }
        catch (NoSuchAlgorithmException e) { throw new AssertionError(e); }
        File[] files = dir.listFiles();
        require(files != null && files.length <= MAX_LIBS + 1);
        Arrays.sort(files);
        byte[] buf = new byte[65536];
        for (File file : files) {
            require(file.isFile() && !Files.isSymbolicLink(file.toPath()));
            sha.update(file.getName().getBytes(StandardCharsets.UTF_8));
            sha.update((byte) 0);
            sha.update(java.nio.ByteBuffer.allocate(8).putLong(file.length()).array());
            try (InputStream in = new FileInputStream(file)) {
                for (int n; (n = in.read(buf)) >= 0;) sha.update(buf, 0, n);
            }
        }
        StringBuilder id = new StringBuilder();
        for (byte b : sha.digest()) id.append(Integer.toHexString((b & 255) + 256).substring(1));
        return id.toString();
    }

    static DriverArchive verified(File root, String id, int api) throws IOException {
        require(id.matches("[a-f0-9]{64}"));
        File dir = new File(root, id);
        require(!Files.isSymbolicLink(dir.toPath()) && id.equals(fingerprint(dir)));
        return new DriverArchive(dir, api);
    }

    static List<DriverArchive> list(File root, int api) {
        List<DriverArchive> result = new ArrayList<>();
        File[] files = root.listFiles();
        if (files != null) for (File dir : files) {
            if (!dir.getName().matches("[a-f0-9]{64}") || Files.isSymbolicLink(dir.toPath())) continue;
            try { result.add(new DriverArchive(dir, api)); }
            catch (IOException ignored) { /* Incomplete or incompatible package. */ }
        }
        result.sort(Comparator.comparing((DriverArchive p) -> p.name).thenComparing(p -> p.id));
        return result;
    }

    void delete() throws IOException { remove(directory); }

    private static void remove(File dir) throws IOException {
        File[] files = dir.listFiles();
        if (files != null) for (File file : files) Files.delete(file.toPath());
        Files.deleteIfExists(dir.toPath());
    }
}
