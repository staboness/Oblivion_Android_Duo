package com.tj.oblivion;

import java.io.BufferedReader;
import java.io.File;
import java.io.IOException;
import java.io.InputStream;
import java.nio.charset.StandardCharsets;
import java.nio.file.FileAlreadyExistsException;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.ArrayList;
import java.util.Collections;
import java.util.LinkedHashSet;
import java.util.List;
import java.util.Map;
import java.util.Set;
import java.util.TreeMap;

/** Bootstrap the PC game's active list. Never replace a player's load order. */
final class OblivionPlugins {
    private OblivionPlugins() {}

    // Keep automatic activation limited to official add-ons. The two
    // plugin-only releases have no BSA; Shivering Isles has four archives.
    private static final String[] OFFICIAL = {
        "DLCShiveringIsles", "Knights", "DLCHorseArmor", "DLCOrrery",
        "DLCFrostcrag", "DLCThievesDen", "DLCMehrunesRazor", "DLCVileLair",
        "DLCSpellTomes", "DLCBattlehornCastle"
    };

    static void prepare(File game, File save) throws IOException {
        // The guest requests Documents/Oblivion, not the My Games INI or .ess directory.
        File directory = new File(save, "Documents/Oblivion");
        if (GameFiles.findCi(directory, "Plugins.txt") != null) return;
        List<String> active = defaults(files(game, false));
        if (active.size() <= 1) return;
        Path dir = Files.createDirectories(directory.toPath());
        Path temp = Files.createTempFile(dir, "plugins-", ".tmp");
        try {
            String text = String.join("\r\n", active) + "\r\n";
            Files.write(temp, text.getBytes(StandardCharsets.US_ASCII));
            Files.move(temp, dir.resolve("Plugins.txt"));
        } catch (FileAlreadyExistsException alreadyConfigured) {
            // A second launcher or mod manager created the list first.
        } finally {
            Files.deleteIfExists(temp);
        }
    }

    static boolean isPlugin(String name) {
        String lower = name.toLowerCase(java.util.Locale.ROOT);
        return lower.endsWith(".esm") || lower.endsWith(".esp");
    }

    static Map<String, File> files(File game, boolean editing) throws IOException {
        File data = GameFiles.findCi(game, "Data");
        File[] entries = data == null ? null : data.listFiles();
        Map<String, File> files = new TreeMap<>(String.CASE_INSENSITIVE_ORDER);
        if (entries != null) for (File entry : entries) {
            String name = entry.getName();
            if (files.put(name, entry) != null && isPlugin(name)) {
                if (!editing) return Collections.emptyMap();
                throw new IOException("Duplicate plugin file: " + name);
            }
        }
        return files;
    }

    static List<String> defaults(Map<String, File> files) throws IOException {
        File master = files.get("Oblivion.esm");
        if (!hasHeader(master, "TES4")) return Collections.emptyList();

        Set<String> order = new LinkedHashSet<>();
        File manifest = files.get("DLCList.txt");
        if (manifest != null && manifest.isFile() && manifest.canRead()) {
            try (BufferedReader in = Files.newBufferedReader(manifest.toPath(), StandardCharsets.ISO_8859_1)) {
                for (String line; (line = in.readLine()) != null; ) {
                    for (String name : OFFICIAL) {
                        if ((name + ".esp").equalsIgnoreCase(line.trim())) order.add(name);
                    }
                }
            }
        }
        // Some installations provide the files without DLCList.txt.
        Collections.addAll(order, OFFICIAL);
        List<String> active = new ArrayList<>();
        active.add(master.getName());
        for (String name : order) {
            File esp = files.get(name + ".esp");
            if (hasHeader(esp, "TES4") && archivesPresent(files, name)) {
                active.add(esp.getName());
            }
        }
        return active;
    }

    static boolean complete(Map<String, File> files, String plugin) {
        for (String name : OFFICIAL)
            if ((name + ".esp").equalsIgnoreCase(plugin)) return archivesPresent(files, name);
        return true;
    }

    private static boolean archivesPresent(Map<String, File> files, String name) {
        if (name.equals("DLCSpellTomes") || name.equals("DLCMehrunesRazor")) return true;
        if (!name.equals("DLCShiveringIsles")) return hasHeader(files.get(name + ".bsa"), "BSA\0");
        for (String part : new String[]{"Meshes", "Textures", "Sounds", "Voices"}) {
            if (!hasHeader(files.get(name + " - " + part + ".bsa"), "BSA\0")) return false;
        }
        return true;
    }

    private static boolean hasHeader(File file, String magic) {
        if (file == null || !file.isFile() || file.length() < 20) return false;
        try (InputStream in = Files.newInputStream(file.toPath())) {
            for (int i = 0; i < magic.length(); ++i) if (in.read() != magic.charAt(i)) return false;
            return true;
        } catch (IOException unreadable) {
            return false;
        }
    }
}
