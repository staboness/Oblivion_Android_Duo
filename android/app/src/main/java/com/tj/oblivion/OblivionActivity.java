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
import android.view.InputDevice;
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
    static final String EXTRA_FRAME_STATS = "frame_stats";
    private GameText gameText;
    private UiWords words;
    UiWords words() { return words; }
    GameText gameText() { return gameText; }

    private final Handler backTimer = new Handler(Looper.getMainLooper());
    private final BackHold backHold = new BackHold(backTimer::postAtTime, backTimer::removeCallbacks, () -> {
        // SDLActivity.onDestroy sends SDL_QUIT and joins the game thread.
        if (!isFinishing() && !isDestroyed()) finishAndRemoveTask();
    });

    @Override public boolean dispatchKeyEvent(KeyEvent event) {
        observeBack(event);
        return super.dispatchKeyEvent(event);
    }

    void observeBack(KeyEvent event) {
        if (event.getKeyCode() == KeyEvent.KEYCODE_BACK && !event.isFromSource(InputDevice.SOURCE_MOUSE)) {
            if (event.getAction() == KeyEvent.ACTION_DOWN)
                backHold.down(event.getDeviceId(), event.getDownTime(), event.getRepeatCount());
            else if (event.getAction() == KeyEvent.ACTION_UP)
                backHold.up(event.getDeviceId(), event.getEventTime(), event.isCanceled());
        }
    }

    void cancelBackHold() { backHold.cancel(); }

    @Override protected void onPause() {
        backHold.cancel();
        super.onPause();
    }

    @Override
    protected String[] getLibraries() {
        return new String[] { "SDL2", "dxvk_d3d9", "main" };
    }

    @Override
    protected String[] getArguments() {
        String game = getIntent().getStringExtra("game");
        if (game == null) return new String[0];
        // DXVK reads this when the presenter is created. Reset a previous cap on Off.
        int limit = LauncherSettings.frameLimit(getIntent().getIntExtra(LauncherSettings.FRAME_LIMIT, 0));
        nativeSetenv("DXVK_FRAME_RATE", Integer.toString(limit));
        DriverRuntime.configure(this);
        String saves = getIntent().getStringExtra(EXTRA_SAVES_DIR);
        if (saves == null) saves = OblivionSaves.directory().getPath();
        List<String> args = new java.util.ArrayList<>();
        java.util.Collections.addAll(args, game, "--saves-dir", saves, "--duo-version", BuildConfig.VERSION_NAME);
        String[] order = getIntent().getStringArrayExtra(PluginSelection.EXTRA_ORDER);
        if (order != null) for (String name : order) {
            args.add("--duo-plugin");
            args.add(name);
        }
        if (getIntent().getBooleanExtra(EXTRA_EMULATOR_INPUT, false)) args.add("--emulator-input");
        if (getIntent().getBooleanExtra(EXTRA_FRAME_STATS, false)) args.add("--duo-frame-stats");
        return args.toArray(new String[0]);
    }

    @Override public void onTrimMemory(int level) {
        super.onTrimMemory(level);
        if (hudScreen != null) hudScreen.trimMemory(level);
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        gameText = new GameText(getIntent().getIntExtra(GameText.LANGUAGE, 1),
                getIntent().getStringExtra(GameText.RECORD_LANGUAGE));
        words = new UiWords(this, gameText.language);
        saveLastExit();
        super.onCreate(savedInstanceState);
    }

    @Override
    protected void onStart() {
        super.onStart();
        if (mBrokenLibraries) return;
        if (getIntent().getBooleanExtra(EXTRA_DUAL_SCREEN, true)) {
            displays = getSystemService(DisplayManager.class);
        }
        if (displays != null) {
            displays.registerDisplayListener(hudDisplays, new Handler(Looper.getMainLooper()));
            updateHudDisplay();
        }
        hudFeed = new HudFeed(this, obui);
        if (getIntent().getBooleanExtra(FpsOverlay.ENABLED, false)) fps = new FpsOverlay(this);
    }

    private FpsOverlay fps;
    private HudFeed hudFeed;

    void updateLowerHud(HudFeed feed) {
        if (hudScreen != null) hudScreen.update(feed);
    }

    @Override
    protected void onStop() {
        if (fps != null) {
            fps.close();
            fps = null;
        }
        if (displays != null) {
            displays.unregisterDisplayListener(hudDisplays);
            displays = null;
        }
        if (hudFeed != null) {
            hudFeed.stop();
            hudFeed = null;
        }
        dismissHud();
        super.onStop();
    }

    @Override
    public void onWindowFocusChanged(boolean hasFocus) {
        if (!hasFocus) backHold.cancel();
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
                obui = ObuiLibrary.load(ObuiLibrary.scan(getAssets(), getIntent().getStringExtra(ObuiFolders.EXTRA_FOLDER)),
                        getIntent().getStringExtra(EXTRA_HUD_THEME));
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
