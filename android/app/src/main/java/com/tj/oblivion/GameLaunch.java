package com.tj.oblivion;

import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.os.Build;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.OutputStreamWriter;
import java.io.Writer;

/** Prepared launch parameters and filesystem work, independent of the settings UI. */
final class GameLaunch {
    final Intent intent;
    private final File destination;
    private final File legacySaves;

    private GameLaunch(Intent intent, File destination, File legacySaves) {
        this.intent = intent;
        this.destination = destination;
        this.legacySaves = legacySaves;
    }

    static GameLaunch prepare(Context context, SharedPreferences prefs, int[] resolution, File destination) throws IOException {
        String folder = prefs.getString("folder", null);
        if (folder == null) throw new IOException("No game folder selected");
        File game = new File(folder);
        File save = new File(game, "port/save");
        File iniDir = new File(save, "Documents/My Games/Oblivion");
        if (!iniDir.isDirectory() && !iniDir.mkdirs()) throw new IOException("Cannot create " + iniDir);
        OblivionPlugins.prepare(game, save);
        LauncherSettings.writePrefs(new File(iniDir, "Oblivion.ini"), resolution, prefs, game);
        int[] aspect = LauncherSettings.ASPECT_V[prefs.getInt("aspect", LauncherSettings.SCREEN)];
        try (Writer out = new OutputStreamWriter(new FileOutputStream(new File(save, "display.cfg")))) {
            out.write(aspect[0] + " " + aspect[1] + "\n");
        }
        try (Writer out = new OutputStreamWriter(new FileOutputStream(new File(save, "touch.cfg")))) {
            out.write((prefs.getBoolean("touch", false) ? "1" : "0") + " "
                    + (prefs.getBoolean("nintendo", false) ? "1" : "0") + "\n");
        }

        try (Writer out = new OutputStreamWriter(new FileOutputStream(new File(save, "controller.cfg")))) {
            out.write((prefs.getBoolean("native_pad", true) ? "1" : "0")
                    + " " + prefs.getInt("pad_prompts", 0) + "\n");
        }

        Intent intent = new Intent(context, OblivionActivity.class);
        intent.putExtra("game", folder);
        intent.putExtra(GameText.LANGUAGE, prefs.getInt(GameText.LANGUAGE, 0));
        intent.putExtra(LauncherSettings.FRAME_LIMIT, prefs.getInt(LauncherSettings.FRAME_LIMIT, 0));
        intent.putExtra(FpsOverlay.ENABLED, prefs.getBoolean(FpsOverlay.ENABLED, true));
        intent.putExtra(OblivionActivity.EXTRA_FRAME_STATS, prefs.getBoolean(OblivionActivity.EXTRA_FRAME_STATS, false));
        // A stale emulator preference must not take over a physical controller.
        intent.putExtra(OblivionActivity.EXTRA_EMULATOR_INPUT,
                "ranchu".equals(Build.HARDWARE) || "goldfish".equals(Build.HARDWARE));
        intent.putExtra(OblivionActivity.EXTRA_DUAL_SCREEN, prefs.getBoolean(OblivionActivity.EXTRA_DUAL_SCREEN, true));
        intent.putExtra(OblivionActivity.EXTRA_JOURNAL_MODE, prefs.getInt(OblivionActivity.EXTRA_JOURNAL_MODE, DuoJournalMode.LIVE.id));
        intent.putExtra(OblivionActivity.EXTRA_DISABLE_NATIVE_JOURNAL, prefs.getBoolean(OblivionActivity.EXTRA_DISABLE_NATIVE_JOURNAL, false));
        intent.putExtra(OblivionActivity.EXTRA_HUD_THEME, prefs.getString(OblivionActivity.EXTRA_HUD_THEME, null));
        intent.putExtra(ObuiFolders.EXTRA_FOLDER, prefs.getString(ObuiFolders.EXTRA_FOLDER, null));
        intent.putExtra(OblivionActivity.EXTRA_SAVES_DIR, destination.getPath());
        File legacy = destination.equals(OblivionSaves.directory()) ? GameFiles.findCi(iniDir, "Saves") : null;
        return new GameLaunch(intent, destination, legacy);
    }

    void prepareFiles() throws IOException {
        File game = new File(intent.getStringExtra("game"));
        String detected = GameLanguage.detect(game);
        intent.putExtra(GameText.RECORD_LANGUAGE, detected);
        int language = GameText.resolveTag(intent.getIntExtra(GameText.LANGUAGE, 0), detected, java.util.Locale.getDefault());
        intent.putExtra(GameText.LANGUAGE, language);
        String[] order = PluginSelection.appliedOrder(game);
        if (order != null) intent.putExtra(PluginSelection.EXTRA_ORDER, order);
        OblivionSaves.prepare(destination, legacySaves);
    }
}
