package com.tj.oblivion;

import android.content.SharedPreferences;
import java.io.BufferedReader;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStreamReader;
import java.io.OutputStreamWriter;
import java.io.Writer;
import java.util.LinkedHashMap;
import java.util.Map;

/** Graphics option schema, native display mode calculation and INI persistence. */
final class LauncherSettings {
    private LauncherSettings() {}

    static final String FRAME_LIMIT = "frame_limit";
    // The launcher stores spinner positions. Keep the order stable across upgrades.
    private static final int[] FRAME_LIMITS = {0, 30, 40, 45, 60};

    static String[] frameLimitNames() {
        String[] names = new String[FRAME_LIMITS.length];
        names[0] = "Off";
        for (int i = 1; i < names.length; ++i) names[i] = FRAME_LIMITS[i] + " FPS";
        return names;
    }

    static int frameLimit(int index) {
        return index >= 0 && index < FRAME_LIMITS.length ? FRAME_LIMITS[index] : 0;
    }

    private static final int[] MODE_HEIGHTS = {1080, 900, 720, 648, 576, 540, 480, 432, 360, 288, 270, 216, 180, 144, 108};

    // Aspect ratio of the picture. Very wide phones (20:9 and up) show the game
    // at 16:9 or so with black bars instead of stretching its UI to the edges.
    static final int SCREEN = 4;
    private static final String[] ASPECTS = {"16:9", "16:10", "4:3", "21:9", "Auto"};
    static final int[][] ASPECT_V = {{16, 9}, {16, 10}, {4, 3}, {21, 9}, {0, 0}};

    static String[] aspects(int[] screen) {
        int a = screen[0], b = screen[1];
        while (b > 0) { int remainder = a % b; a = b; b = remainder; }
        String[] result = ASPECTS.clone();
        if (a > 0) result[SCREEN] = "Auto (" + screen[0]/a + ":" + screen[1]/a + ")";
        return result;
    }

    // Must match bridge_scaled_mode in runtime/d3d9_bridge.cpp: the game only
    // accepts a size from the display mode list.
    static int[][] modes(int[] s, int aspect) {
        int w = s[0], h = s[1];
        int an = ASPECT_V[aspect][0], ad = ASPECT_V[aspect][1];
        if (an == 0) { an = w; ad = h; }
        int top = (int) Math.min(h, (long) w * ad / an);
        java.util.ArrayList<int[]> l = new java.util.ArrayList<>();
        l.add(new int[]{(int) ((long) top * an / ad) & ~1, top});
        for (int mh : MODE_HEIGHTS)
            if (mh < top) l.add(new int[]{(int) ((long) mh * an / ad) & ~1, mh});
        return l.toArray(new int[0][]);
    }

    static String[] modeNames(int[][] m) {
        String[] r = new String[m.length];
        for (int i = 0; i < m.length; i++) r[i] = m[i][0] + " x " + m[i][1];
        return r;
    }

    // The top mode follows the panel. Keep an explicitly lower render height
    // when switching aspect ratio, even when the available indices change.
    static int matchMode(int[][] modes, int height) {
        if (height <= 0) return 0;
        int closest = 0;
        for (int i = 1; i < modes.length; ++i)
            if (Math.abs(modes[i][1] - height) < Math.abs(modes[closest][1] - height)) closest = i;
        return closest;
    }

    static final String[] EFFECTS = {"None", "Bloom", "HDR"};
    static int effect(SharedPreferences prefs) {
        return prefs.getInt("effect", prefs.getBoolean("hdr", false) ? 2 : prefs.getBoolean("bloom", false) ? 1 : 0);
    }
    static final String[] AA = {"Off", "2x", "4x"};
    private static final int[] AA_V = {0, 2, 4};          // iMultiSample
    static final String[] TEXQ = {"Small", "Medium", "Large"};
    private static final int[] TEXQ_V = {2, 1, 0};        // iTexMipMapSkip
    static final String[] SHADOW = {"Low", "Medium", "High"};
    private static final int[] SHADOW_V = {512, 1024, 2048}; // iShadowMapResolution
    static final String[] FADE = {"Short", "Medium", "Far"};
    private static final String[][] FADE_V = {{"2.0", "1.5"}, {"5.0", "3.0"}, {"10.0", "6.0"}};  // objects/items, actors

    /* Oblivion.ini: keep what is there, then apply the options. Key names are the
     * ones the exe registers (see runtime/skyrim_shims.c, oblivion_seed_prefs). */
    static void writePrefs(File out, int[] mode, SharedPreferences prefs, File game) throws IOException {
        LinkedHashMap<String, LinkedHashMap<String, String>> ini = new LinkedHashMap<>();
        readIni(out, ini);
        put(ini, "Display", "iSize W", Integer.toString(mode[0]));
        put(ini, "Display", "iSize H", Integer.toString(mode[1]));
        put(ini, "Display", "bFull Screen", "1");
        int effect = effect(prefs);
        put(ini, "Display", "iMultiSample", effect == 2 ? "0" : Integer.toString(AA_V[prefs.getInt("aa", 0)]));
        put(ini, "Display", "iTexMipMapSkip", Integer.toString(TEXQ_V[prefs.getInt("texq", 1)]));
        put(ini, "Display", "iShadowMapResolution", Integer.toString(SHADOW_V[prefs.getInt("shadow", 0)]));
        put(ini, "Display", "iPresentInterval", prefs.getBoolean("vsync", true) ? "1" : "0");
        String sh = prefs.getBoolean("shadows", false) ? "1" : "0";
        put(ini, "Display", "bDoActorShadows", sh);
        put(ini, "Display", "bShadowsOnGrass", "0");
        put(ini, "Display", "bDoCanopyShadowPass", "0");
        put(ini, "Display", "bDoTallGrassEffect", prefs.getBoolean("grass", false) ? "1" : "0");
        put(ini, "Grass", "bDrawShaderGrass", prefs.getBoolean("grass", false) ? "1" : "0");
        String wr = prefs.getBoolean("water", false) ? "1" : "0";
        put(ini, "Water", "bUseWaterReflections", wr);
        put(ini, "Water", "bUseWaterHiRes", "0");
        put(ini, "BlurShader", "bUseBlurShader", effect == 1 ? "1" : "0");
        put(ini, "BlurShaderHDR", "bDoHighDynamicRange", effect == 2 ? "1" : "0");
        boolean distant = prefs.getBoolean("distant", true);
        put(ini, "LOD", "bDisplayLODLand", prefs.getBoolean("land", distant) ? "1" : "0");
        put(ini, "LOD", "bDisplayLODBuildings", prefs.getBoolean("buildings", distant) ? "1" : "0");
        put(ini, "LOD", "bDisplayLODTrees", prefs.getBoolean("trees", distant) ? "1" : "0");
        String[] f = FADE_V[prefs.getInt("fade", 0)];
        put(ini, "LOD", "fLODFadeOutMultObjects", f[0]);
        put(ini, "LOD", "fLODFadeOutMultItems", f[0]);
        put(ini, "LOD", "fLODFadeOutMultActors", f[1]);
        put(ini, "General", "bUseMyGamesDirectory", "1");
        put(ini, "Controls", "bBackground Keyboard", "0");
        put(ini, "Controls", "bBackground Mouse", "0");
        // Older versions blanked all four keys. Restore the installation's
        // values when enabled, including on an existing save directory.
        File defaults = GameFiles.findCi(game, "Oblivion_default.ini");
        LinkedHashMap<String, LinkedHashMap<String, String>> original = new LinkedHashMap<>();
        if (defaults != null) readIni(defaults, original);
        File data = GameFiles.findCi(game, "Data");
        File video = data == null ? null : GameFiles.findCi(data, "Video");
        boolean animate = prefs.getBoolean("menu_movie", true);
        boolean skip = prefs.getBoolean("skipvid", true);
        movie(ini, original, "sMainMenuMovie", "Map loop.bik", animate, video);
        movie(ini, original, "sMainMenuMovieIntro", "Oblivion iv logo.bik", animate && !skip, video);
        movie(ini, original, "sIntroSequence", "", !skip, video);
        movie(ini, original, "sOblivionIntro", "OblivionIntro.bik", !skip, video);
        try (Writer wr2 = new OutputStreamWriter(new FileOutputStream(out))) {
            for (Map.Entry<String, LinkedHashMap<String, String>> s2 : ini.entrySet()) {
                wr2.write("[" + s2.getKey() + "]\r\n");
                for (Map.Entry<String, String> kv : s2.getValue().entrySet()) wr2.write(kv.getKey() + "=" + kv.getValue() + "\r\n");
                wr2.write("\r\n");
            }
        }
    }

    private static String generalValue(Map<String, LinkedHashMap<String, String>> ini, String name) {
        for (Map.Entry<String, LinkedHashMap<String, String>> section : ini.entrySet()) {
            if (!section.getKey().equalsIgnoreCase("General")) continue;
            for (Map.Entry<String, String> entry : section.getValue().entrySet()) {
                if (entry.getKey().equalsIgnoreCase(name)) return entry.getValue().trim();
            }
        }
        return "";
    }

    private static void movie(LinkedHashMap<String, LinkedHashMap<String, String>> ini,
                              LinkedHashMap<String, LinkedHashMap<String, String>> defaults,
                              String key, String fallback, boolean enable, File video) {
        String value = generalValue(ini, key);
        if (value.isEmpty()) value = generalValue(defaults, key);
        if (value.isEmpty()) value = fallback;
        StringBuilder available = new StringBuilder();
        if (enable && video != null) for (String file : value.split(",")) {
            if (file.trim().isEmpty()) continue;
            File source = GameFiles.findCi(video, file.trim());
            if (source == null || !source.isFile() || !source.canRead() || source.length() == 0) continue;
            if (available.length() != 0) available.append(',');
            available.append(source.getName());
        }
        put(ini, "General", key, available.toString());
    }

    private static void put(LinkedHashMap<String, LinkedHashMap<String, String>> ini, String sec, String k, String v) {
        String sk = sec;
        for (String s : ini.keySet()) if (s.equalsIgnoreCase(sec)) sk = s;
        LinkedHashMap<String, String> m = ini.get(sk);
        if (m == null) ini.put(sk, m = new LinkedHashMap<>());
        String kk = k;
        for (String s : m.keySet()) if (s.equalsIgnoreCase(k)) kk = s;
        m.put(kk, v);
    }

    private static void readIni(File f, LinkedHashMap<String, LinkedHashMap<String, String>> ini) {
        if (!f.exists()) return;
        try (BufferedReader r = new BufferedReader(new InputStreamReader(new FileInputStream(f)))) {
            String sec = "General", line;
            while ((line = r.readLine()) != null) {
                line = line.trim();
                if (line.isEmpty() || line.startsWith(";") || line.startsWith("#")) continue;
                if (line.startsWith("[")) {
                    int e = line.indexOf(']');
                    sec = (e > 0 ? line.substring(1, e) : line.substring(1)).trim();
                    continue;
                }
                int eq = line.indexOf('=');
                if (eq > 0) put(ini, sec, line.substring(0, eq).trim(), line.substring(eq + 1).trim());
            }
        } catch (Exception ignored) {
        }
    }
}
