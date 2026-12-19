package com.tj.oblivion;

import android.content.res.AssetManager;
import android.os.Environment;
import android.util.Log;
import java.io.File;
import java.io.FileInputStream;
import java.io.IOException;
import java.io.InputStream;
import java.nio.file.Files;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Comparator;
import java.util.HashSet;
import java.util.List;
import java.util.Locale;
import java.util.Set;

final class ObuiLibrary {
    private static File directory() {
        return new File(Environment.getExternalStorageDirectory(), "Oblivion UI");
    }

    private static void example(AssetManager assets, File dir, String asset, String name) throws IOException {
        File target = new File(dir, name);
        if (target.exists()) return; // Never replace someone's working copy.
        File part = File.createTempFile(".obui-", ".tmp", dir);
        try (InputStream input = assets.open(asset);
             java.io.OutputStream output = Files.newOutputStream(part.toPath())) {
            byte[] buffer = new byte[16384];
            for (int n; (n = input.read(buffer)) != -1;) output.write(buffer, 0, n);
        } catch (IOException e) {
            part.delete();
            throw e;
        }
        try {
            Files.move(part.toPath(), target.toPath());
        } finally {
            part.delete();
        }
    }

    private static void exportStarterKit(AssetManager assets, File dir) throws IOException {
        // Keep the original root starter for existing workflows; a versioned
        // directory always offers the current, untouched example and guide.
        example(assets, dir, "obui/default.obui", "default.obui");
        example(assets, dir, "guide/README.md", "README.md");
        File version = new File(dir, "Starter kits/" + BuildConfig.VERSION_NAME);
        if (!version.isDirectory() && !version.mkdirs()) throw new IOException("Cannot create " + version);
        example(assets, version, "obui/default.obui", "default.obui");
        example(assets, version, "guide/README.md", "README.md");
    }

    static List<ObuiPack> scan(AssetManager assets) throws IOException {
        List<ObuiPack> packs = new ArrayList<>(ObuiPack.bundled(assets));
        File dir = directory();
        File[] files;
        try {
            if (!dir.isDirectory() && !dir.mkdirs()) return packs;
            try {
                exportStarterKit(assets, dir);
            } catch (IOException e) {
                Log.w("ObuiLibrary", "Could not export the starter kit", e);
            }
            files = dir.listFiles(f -> f.isFile() && f.getName().toLowerCase(Locale.ROOT).endsWith(".obui")
                    && !f.getName().equalsIgnoreCase("default.obui"));
        } catch (SecurityException e) {
            return packs;
        }
        if (files == null) return packs;
        Arrays.sort(files, Comparator.comparing(File::getName, String.CASE_INSENSITIVE_ORDER));
        Set<String> ids = new HashSet<>();
        ids.add("dark-parchment"); // Legacy alias.
        for (ObuiPack pack : packs) ids.add(pack.id);
        for (File file : files) {
            try {
                ObuiPack pack = ObuiPack.describe(file);
                if (ids.add(pack.id)) packs.add(pack);
            } catch (IOException | SecurityException | IllegalArgumentException e) {
                Log.w("ObuiLibrary", "Skipping " + file.getName(), e);
            }
        }
        return packs;
    }

    static ObuiPack load(List<ObuiPack> packs, String id) {
        ObuiPack choice = ObuiPack.select(packs, id);
        if (choice.source == null) return choice;
        try {
            ObuiPack loaded = ObuiPack.read(new FileInputStream(choice.source));
            if (loaded.id.equals(choice.id)) return loaded;
        } catch (IOException | SecurityException | IllegalArgumentException e) {
            Log.w("ObuiLibrary", "Could not load " + choice.id, e);
        }
        return packs.get(0);
    }
}
