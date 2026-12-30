package com.tj.oblivion;

import android.app.ActivityManager;
import android.app.ApplicationExitInfo;
import android.hardware.display.DisplayManager;
import android.os.Build;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.util.Log;
import android.view.Display;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.View;
import android.view.WindowManager;
import java.io.File;
import java.io.FileWriter;
import java.io.IOException;
import java.util.Date;
import java.util.List;
import org.libsdl.app.SDLActivity;

public class OblivionActivity extends SDLActivity {
    static final String EXTRA_EMULATOR_INPUT = "emulator_input";
    static final String EXTRA_DUAL_SCREEN = "dual_screen";
    static final String EXTRA_JOURNAL_MODE = "journal_mode";
    static final String EXTRA_DISABLE_NATIVE_JOURNAL = "disable_native_journal";
    static final String EXTRA_HUD_THEME = "hud_theme";
    static final String EXTRA_SAVES_DIR = "saves_dir";

    @Override
    protected String[] getLibraries() {
        return new String[] { "SDL2", "dxvk_d3d9", "main" };
    }

    @Override
    protected String[] getArguments() {
        String game = getIntent().getStringExtra("game");
        if (game == null) return new String[0];
        String saves = getIntent().getStringExtra(EXTRA_SAVES_DIR);
        if (saves == null) saves = OblivionSaves.directory().getPath();
        if (getIntent().getBooleanExtra(EXTRA_EMULATOR_INPUT, false)) {
            return new String[] { game, "--emulator-input", "--saves-dir", saves, "--duo-version", BuildConfig.VERSION_NAME };
        }
        return new String[] { game, "--saves-dir", saves, "--duo-version", BuildConfig.VERSION_NAME };
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        saveLastExit();
        super.onCreate(savedInstanceState);
    }

    @Override
    protected void onStart() {
        super.onStart();
        if (mBrokenLibraries || !getIntent().getBooleanExtra(EXTRA_DUAL_SCREEN, true)) return;
        displays = getSystemService(DisplayManager.class);
        if (displays != null) {
            displays.registerDisplayListener(hudDisplays, new Handler(Looper.getMainLooper()));
            updateHudDisplay();
        }
    }

    @Override
    protected void onStop() {
        if (displays != null) {
            displays.unregisterDisplayListener(hudDisplays);
            displays = null;
        }
        dismissHud();
        super.onStop();
    }

    @Override
    public void onWindowFocusChanged(boolean hasFocus) {
        super.onWindowFocusChanged(hasFocus);
        if (hasFocus && hudScreen == null) updateHudDisplay();
    }

    // Dispatch to the same SDL surface as a physical event on the main
    // display. Preserve the device ID, source, axes, repeats and key-up.
    void forwardHudKey(KeyEvent event) {
        View surface = mSurface;
        if (hudScreen != null && surface != null) surface.dispatchKeyEvent(event);
    }

    void forwardHudMotion(MotionEvent event) {
        View surface = mSurface;
        if (hudScreen != null && surface != null) surface.dispatchGenericMotionEvent(event);
    }

    private OblivionHud hudScreen;
    private ObuiPack obui;
    private DisplayManager displays;
    private final DisplayManager.DisplayListener hudDisplays = new DisplayManager.DisplayListener() {
        @Override public void onDisplayAdded(int id) { updateHudDisplay(); }
        @Override public void onDisplayRemoved(int id) { updateHudDisplay(); }
        @Override public void onDisplayChanged(int id) { updateHudDisplay(); }
    };

    private void dismissHud() {
        if (hudScreen == null) return;
        OblivionHud old = hudScreen;
        hudScreen = null;
        old.dismiss();
    }

    private void updateHudDisplay() {
        if (displays == null || isFinishing() || isDestroyed()) return;
        Display display = SecondaryDisplay.find(displays, getWindowManager().getDefaultDisplay().getDisplayId());
        if (hudScreen != null && display != null && hudScreen.getDisplay().getDisplayId() == display.getDisplayId()) {
            return;
        }
        dismissHud();
        String game = getIntent().getStringExtra("game");
        if (display == null || game == null) return;
        if (obui == null) {
            try {
                obui = ObuiLibrary.load(ObuiLibrary.scan(getAssets()), getIntent().getStringExtra(EXTRA_HUD_THEME));
            } catch (IOException e) {
                Log.w("OblivionHud", "Could not open the bundled OBUI archive", e);
                return;
            }
        }
        OblivionHud next = new OblivionHud(this, display, new File(game), obui);
        next.setOnDismissListener(dialog -> {
            if (hudScreen == next) hudScreen = null;
        });
        try {
            next.show();
            hudScreen = next;
        } catch (WindowManager.InvalidDisplayException e) {
            next.closeHud();
            Log.w("OblivionHud", "Could not open HUD on display " + display.getDisplayId(), e);
        }
    }

    /* Why the previous run ended (crash, low memory kill, ...), kept in
     * files/last_exit.txt since log.txt is replaced on every launch. */
    private void saveLastExit() {
        if (Build.VERSION.SDK_INT < 30) return;
        try {
            ActivityManager am = (ActivityManager) getSystemService(ACTIVITY_SERVICE);
            List<ApplicationExitInfo> l = am.getHistoricalProcessExitReasons(null, 0, 3);
            String game = getIntent().getStringExtra("game");
            File dir = game != null ? new File(game, "port") : null;
            if (dir != null) dir.mkdirs();
            if (l.isEmpty() || dir == null) return;
            try (FileWriter w = new FileWriter(new File(dir, "last_exit.txt"))) {
                for (ApplicationExitInfo e : l) {
                    w.write(new Date(e.getTimestamp()) + ": reason " + reasonName(e.getReason())
                            + " status " + e.getStatus() + " importance " + e.getImportance()
                            + " pss " + e.getPss() / 1024 + "MB rss " + e.getRss() / 1024 + "MB"
                            + " desc " + e.getDescription() + "\n");
                }
                ActivityManager.MemoryInfo mi = new ActivityManager.MemoryInfo();
                am.getMemoryInfo(mi);
                w.write("device RAM " + mi.totalMem / (1 << 20) + "MB, available now " + mi.availMem / (1 << 20)
                        + "MB, low-memory threshold " + mi.threshold / (1 << 20) + "MB\n");
            }
        } catch (Exception ignored) {
        }
    }

    private static String reasonName(int r) {
        switch (r) {
        case ApplicationExitInfo.REASON_LOW_MEMORY: return "LOW_MEMORY";
        case ApplicationExitInfo.REASON_CRASH: return "CRASH_JAVA";
        case ApplicationExitInfo.REASON_CRASH_NATIVE: return "CRASH_NATIVE";
        case ApplicationExitInfo.REASON_SIGNALED: return "SIGNALED";
        case ApplicationExitInfo.REASON_ANR: return "ANR";
        case ApplicationExitInfo.REASON_EXIT_SELF: return "EXIT_SELF";
        case ApplicationExitInfo.REASON_USER_REQUESTED: return "USER_REQUESTED";
        case ApplicationExitInfo.REASON_EXCESSIVE_RESOURCE_USAGE: return "EXCESSIVE_RESOURCE_USAGE";
        case ApplicationExitInfo.REASON_OTHER: return "OTHER";
        default: return "code " + r;
        }
    }
}
