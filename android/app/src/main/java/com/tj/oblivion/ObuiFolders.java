package com.tj.oblivion;

import java.io.File;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Comparator;
import java.util.List;
import java.util.Locale;

/** Search in predictable order. Never walk into starter kits or other subfolders. */
final class ObuiFolders {
    private ObuiFolders() {}
    static final String EXTRA_FOLDER = "obui_extra_folder";

    static List<File> candidates(File standard, String extra) {
        List<File> files = new ArrayList<>();
        collect(standard, true, files);
        if (extra != null && !extra.isEmpty()) {
            File custom = new File(extra);
            if (custom.isAbsolute() && !custom.equals(standard)) collect(custom, false, files);
        }
        return files;
    }

    private static void collect(File dir, boolean standard, List<File> files) {
        try {
            File[] entries = dir.listFiles(f -> f.getName().toLowerCase(Locale.ROOT).endsWith(".obui")
                    && !(standard && f.getName().equalsIgnoreCase("default.obui")) && f.isFile());
            if (entries == null) return;
            Arrays.sort(entries, Comparator.comparing(File::getName, String.CASE_INSENSITIVE_ORDER)
                    .thenComparing(File::getName));
            files.addAll(Arrays.asList(entries));
        } catch (SecurityException unavailable) {
            // External volumes can disappear independently.
        }
    }
}
