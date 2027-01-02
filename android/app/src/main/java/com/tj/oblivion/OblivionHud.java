package com.tj.oblivion;

import android.app.Presentation;
import android.graphics.Color;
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
import android.view.ViewGroup;
import android.view.Window;
import android.view.WindowInsets;
import android.view.WindowInsetsController;
import android.view.WindowManager;
import android.webkit.WebResourceRequest;
import android.webkit.WebResourceResponse;
import android.webkit.WebView;
import android.webkit.WebViewClient;
import android.widget.FrameLayout;
import java.io.File;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

final class OblivionHud extends Presentation {
    private final ObuiPack pack;
    private final OblivionActivity owner;
    private final boolean profile;
    static native void postTime(boolean journal, long ns);
    private final Handler ui = new Handler(Looper.getMainLooper());
    private final ExecutorService iconsWorker = Executors.newSingleThreadExecutor();
    private final ExecutorService mapsWorker = Executors.newSingleThreadExecutor();
    private final HudIconLoader icons;
    private final File gameFolder;
    private final String[] iconPaths = {"", ""};

    private FrameLayout content;
    private WebView web;
    private DuoJournal journal;
    private boolean started;
    private boolean watching;
    private boolean pageReady;
    private long revision = -1;

    OblivionHud(OblivionActivity owner, Display display, File gameFolder, ObuiPack pack) {
        super(owner, display, R.style.OblivionLauncherTheme);
        this.owner = owner;
        profile = owner.getIntent().getBooleanExtra(OblivionActivity.EXTRA_FRAME_STATS, false);
        icons = new HudIconLoader(gameFolder);
        this.gameFolder = gameFolder;
        this.pack = pack;
    }

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        setCancelable(false);
        configureDisplay(getWindow());
        iconsWorker.execute(icons::prepare);
        mapsWorker.execute(() -> icons.loadPng("Menus\\Map\\World\\cyrodiil_resized.dds"));
        content = new FrameLayout(getContext());
        content.setBackgroundColor(pack.appearance.paper(getContext()));
        web = new WebView(getContext());
        web.setBackgroundColor(Color.TRANSPARENT);
        web.getSettings().setJavaScriptEnabled(true);
        web.getSettings().setAllowFileAccess(false);
        web.getSettings().setAllowContentAccess(false);
        web.getSettings().setBlockNetworkLoads(true);
        web.setWebViewClient(new WebViewClient() {
            @Override
            public WebResourceResponse shouldInterceptRequest(WebView view, WebResourceRequest request) {
                WebResourceResponse texture = DuoJournal.texture(request.getUrl(), icons);
                return texture != null ? texture : pack.intercept(request.getUrl());
            }

            @Override
            public boolean shouldOverrideUrlLoading(WebView view, WebResourceRequest request) {
                return !ObuiPack.PAGE.equals(request.getUrl().toString());
            }

            @Override public void onPageFinished(WebView view, String url) {
                if (!ObuiPack.PAGE.equals(url) || view != web || pageReady) return;
                view.evaluateJavascript("if (typeof window.setDuoLanguage === 'function') window.setDuoLanguage("
                        + JSONObject.quote(owner.gameText().language) + ")", null);
                // Resolve both capabilities together. The journal must exist
                // before startWatching configures input for this Presentation.
                view.evaluateJavascript(
                        "typeof window.updateHud === 'function' && typeof window.updateIcon === 'function'"
                                + " ? (typeof window.renderDuoJournal === 'function' ? 2 : 1) : 0",
                        capabilities -> {
                            if (view != web || pageReady) return;
                            pageReady = "1".equals(capabilities) || "2".equals(capabilities);
                            if (!pageReady) {
                                Log.w("OblivionHud", "OBUI page could not start: " + pack.id);
                                return;
                            }
                            if ("2".equals(capabilities)) {
                                journal = new DuoJournal(owner, view, pack.appearance, gameFolder,
                                        path -> iconsWorker.execute(() -> icons.loadPng(path)),
                                        revision -> mapsWorker.execute(() -> DuoJournal.localMap(icons, revision)));
                            }
                            startWatching();
                        });
            }
        });
        content.addView(web, new FrameLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT));
        setContentView(content);
        web.loadUrl(ObuiPack.PAGE);
    }

    private static void configureDisplay(Window window) {
        window.addFlags(WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE
                | WindowManager.LayoutParams.FLAG_NOT_TOUCHABLE | WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON
                | WindowManager.LayoutParams.FLAG_LAYOUT_IN_SCREEN | WindowManager.LayoutParams.FLAG_DRAWS_SYSTEM_BAR_BACKGROUNDS);
        window.setStatusBarColor(Color.TRANSPARENT);
        window.setNavigationBarColor(Color.TRANSPARENT);
        if (Build.VERSION.SDK_INT >= 29) {
            window.setStatusBarContrastEnforced(false);
            window.setNavigationBarContrastEnforced(false);
        }
        if (Build.VERSION.SDK_INT >= 30) {
            window.setDecorFitsSystemWindows(false);
            WindowManager.LayoutParams attributes = window.getAttributes();
            attributes.setFitInsetsTypes(0);
            window.setAttributes(attributes);
        } else {
            window.getDecorView().setSystemUiVisibility(View.SYSTEM_UI_FLAG_LAYOUT_STABLE
                    | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION
                    | View.SYSTEM_UI_FLAG_FULLSCREEN | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY);
        }
    }

    @Override
    protected void onStart() {
        super.onStart();
        getWindow().setLayout(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT);
        if (Build.VERSION.SDK_INT >= 30) {
            WindowInsetsController controls = getWindow().getInsetsController();
            if (controls != null) {
                controls.setSystemBarsBehavior(WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
                controls.hide(WindowInsets.Type.systemBars());
            }
        }
        started = true;
        startWatching();
    }

    @Override public void onWindowFocusChanged(boolean focused) {
        super.onWindowFocusChanged(focused);
        if (!focused) owner.cancelBackHold();
    }

    @Override public boolean dispatchKeyEvent(KeyEvent event) {
        if (watching && journal != null && !journal.isEditing()) {
            owner.observeBack(event);
            int code = event.getKeyCode();
            boolean pad = KeyEvent.isGamepadButton(code) || event.isFromSource(InputDevice.SOURCE_DPAD)
                    || event.isFromSource(InputDevice.SOURCE_GAMEPAD)
                    || event.isFromSource(InputDevice.SOURCE_JOYSTICK);
            // Do not let WebView synthesize focus navigation/clicks for the pad.
            if (pad || (!event.isSystem() && event.isFromSource(InputDevice.SOURCE_KEYBOARD))) {
                owner.forwardHudKey(event);
                return true;
            }
        }
        return super.dispatchKeyEvent(event);
    }

    @Override public boolean dispatchGenericMotionEvent(MotionEvent event) {
        if (watching && journal != null && !journal.isEditing()
                && event.isFromSource(InputDevice.SOURCE_JOYSTICK)) {
            owner.forwardHudMotion(event);
            return true;
        }
        return super.dispatchGenericMotionEvent(event);
    }

    @Override public boolean dispatchTouchEvent(MotionEvent event) {
        // Even the passive HUD must catch taps instead of touching the launcher.
        if (journal != null && !journal.isActive()) return true;
        return super.dispatchTouchEvent(event);
    }

    private void startWatching() {
        if (!started || !pageReady || watching) return;
        watching = true;
        if (journal != null) {
            journal.start();
            // The launcher underneath a non-focusable Presentation otherwise
            // becomes the destination for controller input after a touch.
            getWindow().clearFlags(WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE
                    | WindowManager.LayoutParams.FLAG_NOT_TOUCHABLE);
        }
        Log.i("OblivionHud", "Loaded OBUI theme " + pack.id);
    }

    @Override
    protected void onStop() {
        closeHud();
        super.onStop();
    }

    void trimMemory(int level) {
        icons.trimMemory(level);
    }

    void closeHud() {
        started = false;
        if (journal != null) {
            journal.stop();
            journal = null;
        }
        watching = false;
        ui.removeCallbacksAndMessages(null);
        iconsWorker.shutdownNow();
        mapsWorker.shutdownNow();
        if (web != null) {
            content.removeView(web);
            web.destroy();
            web = null;
        }
    }

    void update(HudFeed feed) {
        if (!watching || !pageReady) return;
        if (journal != null) journal.poll();
        if (revision == feed.webRevision) return;
        long start = profile ? System.nanoTime() : 0;
        render(feed);
        if (profile) postTime(false, System.nanoTime() - start);
        revision = feed.webRevision;
    }

    private void render(HudFeed feed) {
        boolean ready = feed.ready;
        float[] values = feed.values;
        JSONObject state = new JSONObject();
        try {
            state.put("ready", ready);
            if (ready) {
                JSONArray metrics = new JSONArray();
                for (int i = 0; i < 7; ++i) metrics.put(values[i]);
                if (values[8] > 0) {
                    state.put("charge", new JSONObject().put("current", values[7]).put("max", values[8]));
                }
                state.put("values", metrics);
                state.put("weapon", feed.text(0));
                state.put("spell", feed.text(2));
                if (!feed.text(4).isEmpty()) state.put("effects", new JSONArray(feed.text(4)));
                if (!feed.text(6).isEmpty()) {
                    JSONArray goals = new JSONArray(feed.text(6));
                    JSONArray bearings = new JSONArray(), doors = new JSONArray();
                    for (int i = 0; i < goals.length(); i++) {
                        JSONArray goal = goals.getJSONArray(i);
                        bearings.put(goal.getInt(0));
                        doors.put(goal.getBoolean(1));
                    }
                    state.put("questBearings", bearings);
                    state.put("questThroughDoors", doors);
                }
            }
        } catch (JSONException e) {
            throw new IllegalStateException("Invalid HUD snapshot", e);
        }
        web.evaluateJavascript("window.updateHud(" + state + ")", null);
        requestIcon(0, ready ? feed.text(1) : "");
        requestIcon(1, ready ? feed.text(3) : "");
    }

    private void requestIcon(int slot, String path) {
        if (path.equals(iconPaths[slot])) return;
        iconPaths[slot] = path;
        if (path.isEmpty()) {
            showIcon(slot, "");
            return;
        }
        iconsWorker.execute(() -> {
            String icon = icons.load(path);
            ui.post(() -> {
                if (watching && path.equals(iconPaths[slot])) showIcon(slot, icon);
            });
        });
    }

    private void showIcon(int slot, String icon) {
        web.evaluateJavascript("window.updateIcon(" + slot + "," + JSONObject.quote(icon) + ")", null);
    }

    static native void observe(boolean active);
    static native long readSnapshot(float[] values, byte[][] fields, long revision);
}
