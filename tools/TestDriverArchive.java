package com.tj.oblivion;

import java.io.*;
import java.util.Arrays;
import java.util.zip.*;

/** Runs with Android's own org.json and ZIP implementation. Never loads a library. */
public final class TestDriverArchive {
    private static final String META = "{\"schemaVersion\":1,\"name\":\"Test\",\"minApi\":28,"
            + "\"libraryName\":\"vulkan.test.so\",\"driverVersion\":\"1.0\"}";
    private static byte[] elf() {
        return Arrays.copyOf(new byte[]{127,69,76,70,2,1,1,0,0,0,0,0,0,0,0,0,3,0,(byte)183}, 128);
    }
    private static ByteArrayInputStream zip(String json, String file, byte[] payload) throws Exception {
        ByteArrayOutputStream data = new ByteArrayOutputStream();
        try (ZipOutputStream zip = new ZipOutputStream(data)) {
            zip.putNextEntry(new ZipEntry("meta.json"));
            zip.write(json.getBytes("UTF-8"));
            zip.closeEntry();
            zip.putNextEntry(new ZipEntry(file));
            zip.write(payload);
            zip.closeEntry();
            zip.putNextEntry(new ZipEntry("readme.txt"));
            zip.write(1);
            zip.closeEntry();
        }
        return new ByteArrayInputStream(data.toByteArray());
    }
    private static void reject(File root, String json, String file, byte[] bytes) throws Exception {
        try {
            DriverArchive.install(root, zip(json, file, bytes), 34);
            throw new AssertionError("Invalid archive accepted");
        } catch (IOException expected) {}
    }
    public static void main(String[] args) throws Exception {
        File root = new File(args[0], "drivers");
        String name = "vulkan.test.so";
        reject(root, META, "../vulkan.test.so", elf());
        reject(root, META, "other.so", elf());
        reject(root, META, name, new byte[128]);
        reject(root, META.replace("28","99"), name, elf());
        reject(root, META.replace("Version\":1","Version\":2"), name, elf());
        reject(root, META.replace(name,"../"+name), name, elf());
        reject(root, "{", name, elf());
        byte[] bad = elf();
        bad[18] = 62;
        reject(root, META, name, bad);
        if (root.list().length != 0) throw new AssertionError("Import staging left behind");
        DriverArchive first = DriverArchive.install(root, zip(META, name, elf()), 34);
        DriverArchive second = DriverArchive.install(root, zip(META, name, elf()), 34);
        if (DriverArchive.list(root, 34).size() != 1 || !first.id.equals(second.id)
                || first.directory.list().length != 2) throw new AssertionError("Duplicate or unknown file");
        DriverArchive loaded = DriverArchive.verified(root, first.id, 34);
        if (!loaded.name.equals("Test") || !loaded.version.equals("1.0")) throw new AssertionError("Metadata");
        File modified = new File(loaded.directory, name);
        if (!modified.delete() || !modified.createNewFile()) throw new AssertionError("Test setup");
        try {
            DriverArchive.verified(root, first.id, 34);
            throw new AssertionError("Modified library accepted");
        } catch (IOException expected) {}
        first.delete();
        if (!root.delete()) throw new AssertionError("Driver removal failed");
        System.out.println("Android driver import, metadata, deduplication, integrity, deletion and rejection checks passed");
    }
}
