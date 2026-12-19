package com.tj.oblivion;

import android.content.SharedPreferences;
import java.io.File;
import java.util.ArrayList;
import java.util.List;

/** Validates the exact executable builds used by the static recompiler. */
final class GameFiles {
    private GameFiles() {}

    static File findCi(File dir, String name) {
        File f = new File(dir, name);
        if (f.exists()) return f;
        String[] l = dir.list();
        if (l != null) for (String s : l) if (s.equalsIgnoreCase(name)) return new File(dir, s);
        return null;
    }

    // SHA-1 of the Steam Oblivion.exe (1.2.0.416) the port was recompiled from:
    // untested builds may have different code or addresses and can crash.
    private static final String SHA_OBLIVION_STEAM = "42b5268a3dc938683c3fe9ea6bdac99744ac6121";
    // the same exe with the Steam wrapper removed (tools/unpack_oblivion.py)
    private static final String SHA_OBLIVION_UNPACKED = "0881ee045b332bdab266ecccdd1f2279b89be41d";

    /* SHA-1 as hex, cached by path, size and modification time; null if unreadable. */
    private static String sha1(File f, SharedPreferences prefs) {
        String key = "sha1:" + f.getAbsolutePath(), stamp = f.length() + ":" + f.lastModified();
        String cached = prefs.getString(key, null);
        if (cached != null && cached.startsWith(stamp + "=")) return cached.substring(stamp.length() + 1);
        try (java.io.InputStream in = new java.io.FileInputStream(f)) {
            java.security.MessageDigest md = java.security.MessageDigest.getInstance("SHA-1");
            byte[] buf = new byte[1 << 16];
            for (int n; (n = in.read(buf)) > 0; ) md.update(buf, 0, n);
            StringBuilder sb = new StringBuilder();
            for (byte b : md.digest()) sb.append(String.format("%02x", b));
            String hex = sb.toString();
            prefs.edit().putString(key, stamp + "=" + hex).apply();
            return hex;
        } catch (Exception e) {
            return null;
        }
    }

    /* Returns the list of problems with the folder (empty when it is ready). */
    static List<String> checkFolder(String path, SharedPreferences prefs) {
        List<String> bad = new ArrayList<>();
        if (path == null) { bad.add("no folder chosen"); return bad; }
        File d = new File(path);
        if (!d.isDirectory()) { bad.add("folder not found"); return bad; }
        File data = findCi(d, "Data");
        File esm = data != null ? findCi(data, "Oblivion.esm") : null;
        if (data == null) bad.add("Data folder missing");
        else if (esm == null) bad.add(data.canRead() ? "Data/Oblivion.esm missing" : "cannot read the Data folder");
        else if (!esm.canRead()) bad.add("cannot read Data/Oblivion.esm");
        File exe = findCi(d, "Oblivion.exe");
        if (exe == null) bad.add("Oblivion.exe missing");
        else {
            String got = sha1(exe, prefs);
            if (got == null) bad.add("cannot read Oblivion.exe");
            else if (!got.equals(SHA_OBLIVION_STEAM) && !got.equals(SHA_OBLIVION_UNPACKED))
                bad.add("Unsupported Oblivion.exe build (tested: Steam 1.2.0.416; SHA-1 " + got.substring(0, 8) + ")");
        }
        for (String n : new String[] {"d3dx9_27.dll", "binkw32.dll"})
            if (findCi(d, n) == null) bad.add(n + " missing");
        return bad;
    }
}
