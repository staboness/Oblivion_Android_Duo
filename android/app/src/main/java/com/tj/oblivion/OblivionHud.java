package com.tj.oblivion;

import android.app.Presentation;
import android.graphics.Color;
import android.os.Build;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.util.Log;
import android.view.Display;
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
import java.nio.charset.Charset;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

final class OblivionHud extends Presentation {
    private static final Charset GUEST_TEXT = Charset.forName("windows-1252");
    private final ObuiPack pack;
    private final OblivionActivity owner;
    private final Handler ui = new Handler(Looper.getMainLooper());
    private final ExecutorService iconsWorker = Executors.newSingleThreadExecutor();
    private final ExecutorService mapsWorker = Executors.newSingleThreadExecutor();
    private final HudIconLoader icons;
    private final float[] values = new float[9];
    private final File gameFolder;
    private final byte[][] equipment = new byte[4][];
    private final String[] iconPaths = {"", ""};
    private final Runnable update = this::update;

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
        icons = new HudIconLoader(gameFolder);
        this.gameFolder = gameFolder;
        this.pack = pack;
    }

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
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
                view.evaluateJavascript("typeof window.updateHud === 'function' && typeof window.updateIcon === 'function'",
                        ready -> {
                            if (view != web) return;
                            pageReady = "true".equals(ready);
                            if (!pageReady) {
                                Log.w("OblivionHud", "OBUI page could not start: " + pack.id);
                                return;
                            }
                            view.evaluateJavascript("typeof window.renderDuoJournal === 'function'", journalReady -> {
                                if (view != web || !"true".equals(journalReady)) return;
                                journal = new DuoJournal(owner, getWindow(), view, pack.appearance, gameFolder,
                                        path -> iconsWorker.execute(() -> icons.loadPng(path)),
                                        revision -> mapsWorker.execute(() -> DuoJournal.localMap(icons, revision)));
                                if (watching) journal.start();
                            });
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

    private void startWatching() {
        if (!started || !pageReady || watching) return;
        watching = true;
        observe(true);
        if (journal != null) journal.start();
        ui.post(update);
        Log.i("OblivionHud", "Loaded OBUI theme " + pack.id);
    }

    @Override
    protected void onStop() {
        closeHud();
        super.onStop();
    }

    void closeHud() {
        started = false;
        if (journal != null) {
            journal.stop();
            journal = null;
        }
        if (watching) observe(false);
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

    private void update() {
        if (!watching || !pageReady) return;
        if (journal != null) journal.poll();
        long version = readSnapshot(values, equipment, revision);
        if (version != revision) {
            revision = version;
            render(version > 0);
        }
        ui.postDelayed(update, 100);
    }

    private void render(boolean ready) {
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
                state.put("weapon", text(0));
                state.put("spell", text(2));
            }
        } catch (JSONException e) {
            throw new IllegalStateException("Invalid HUD snapshot", e);
        }
        web.evaluateJavascript("window.updateHud(" + state + ")", null);
        requestIcon(0, ready ? text(1) : "");
        requestIcon(1, ready ? text(3) : "");
    }

    private String text(int index) {
        return new String(equipment[index], GUEST_TEXT);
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

    private static native void observe(boolean active);
    private static native long readSnapshot(float[] values, byte[][] equipment, long revision);
}
