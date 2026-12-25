package com.tj.oblivion;

import android.graphics.Typeface;
import android.net.Uri;
import android.text.Html;
import android.util.Log;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.view.Window;
import android.view.WindowManager;
import android.webkit.WebMessage;
import android.webkit.WebMessagePort;
import android.webkit.WebResourceResponse;
import android.webkit.WebView;
import android.widget.Button;
import android.widget.FrameLayout;
import android.widget.HorizontalScrollView;
import android.widget.LinearLayout;
import android.widget.TextView;
import java.io.ByteArrayInputStream;
import java.io.File;
import java.nio.charset.Charset;
import java.util.function.Consumer;
import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

final class DuoJournal {
    private static final Charset GUEST_TEXT = Charset.forName("windows-1252");
    private static final Uri ORIGIN = Uri.parse("https://obui.invalid");
    private static final String TEXTURE_PREFIX = "/journal-texture/";
    private static final String LOCAL_MAP_PREFIX = "/journal-local/";
    private static final int INSPECT_ROW = 4, CLOSE = 5, ANSWER = 7, DROP_ROW = 8, QUANTITY = 9;
    private static final String[] CONFIRM = {"", "A", "B", "×", ""};
    private static final String[] BACK = {"", "B", "A", "○", ""};

    private final OblivionActivity owner;
    private final Window display;
    private final WebView web;
    private final ObuiAppearance appearance;
    private final CheatMenu cheats;
    private final Consumer<String> prefetch;
    private final Consumer<Integer> prefetchLocalMap;
    private int prefetchedMapRevision;
    private int prefetchedGeneration = -1;
    private final long[] revision = {-1};
    private FrameLayout upper;
    private LinearLayout actions;
    private LinearLayout confirmation;
    private WebMessagePort port;
    private final DuoJournalMode mode;
    private final boolean disableNative;
    private boolean running;
    private boolean active;
    private boolean blocked;
    private String currentConfirmation = "";

    DuoJournal(OblivionActivity owner, Window display, WebView web, ObuiAppearance appearance, File gameFolder,
               Consumer<String> prefetch, Consumer<Integer> prefetchLocalMap) {
        this.owner = owner;
        mode = DuoJournalMode.fromId(owner.getIntent().getIntExtra(OblivionActivity.EXTRA_JOURNAL_MODE,
                DuoJournalMode.LIVE.id));
        disableNative = mode.allowsDisableNative() && owner.getIntent().getBooleanExtra(
                OblivionActivity.EXTRA_DISABLE_NATIVE_JOURNAL, false);
        this.display = display;
        this.web = web;
        this.appearance = appearance;
        cheats = new CheatMenu(display, web, appearance, gameFolder);
        this.prefetch = prefetch;
        this.prefetchLocalMap = prefetchLocalMap;
    }

    void start() {
        WebMessagePort[] pair = web.createWebMessageChannel();
        port = pair[0];
        port.setWebMessageCallback(new WebMessagePort.WebMessageCallback() {
            @Override
            public void onMessage(WebMessagePort endpoint, WebMessage message) {
                String data = message.getData();
                if (!running || !active || blocked || data == null || data.length() > 96) return;
                try {
                    JSONArray command = new JSONArray(data);
                    if (command.length() != 4) return;
                    int operation = command.getInt(0);
                    if (cheats.visible() || confirmation != null) return;
                    if (operation == 10) { cheats.open(); return; }
                    if ((operation >= 1 && operation <= INSPECT_ROW) || operation == CLOSE || operation == DROP_ROW) {
                        request(operation, command.getInt(1), command.getInt(2), command.getBoolean(3));
                    }
                } catch (JSONException ignored) {
                    // Ignore messages that do not match the journal's command format.
                }
            }
        });
        web.postWebMessage(new WebMessage("oblivion-duo-journal", new WebMessagePort[]{pair[1]}), ORIGIN);
        running = true;
        enable(true, mode == DuoJournalMode.PAUSED, disableNative);
    }

    void stop() {
        cheats.stop();
        if (running) enable(false, mode == DuoJournalMode.PAUSED, disableNative);
        running = false;
        if (port != null) {
            port.close();
            port = null;
        }
        removeConfirmation();
        setActive(false);
    }

    void poll() {
        if (!running) return;
        cheats.poll();
        byte[] bytes = read(revision, revision[0]);
        if (bytes == null) return;
        try {
            JSONObject state = new JSONObject(new String(bytes, GUEST_TEXT));
            setActive(state.has("section"));
            blocked = state.optInt("modal") != 0;
            if (!active || blocked) cheats.close();
            prefetchIcons(state);
            web.evaluateJavascript("window.renderDuoJournal(" + state + ")", null);
            renderConfirmation(state);
        } catch (JSONException e) {
            Log.w("DuoJournal", "Invalid engine journal snapshot", e);
        }
    }

    // Start the first screen of icons while WebView is still building the
    // rows. Focus and selection updates reuse the same row generation.
    private void prefetchIcons(JSONObject state) {
        int mapRevision = state.optInt("localMapPreload", state.optInt("mapRevision"));
        if (mapRevision != 0 && mapRevision != prefetchedMapRevision) {
            prefetchedMapRevision = mapRevision;
            prefetchLocalMap.accept(mapRevision);
        }
        int generation = state.optInt("generation", -1);
        if (generation == prefetchedGeneration) return;
        prefetchedGeneration = generation;
        int section = state.optInt("section", -1);
        JSONArray rows = state.optJSONArray("rows");
        if (section == 3 && state.optInt("page") == 2) {
            String path = state.optString("map");
            if (!path.isEmpty()) prefetch.accept(path);
        }
        if (rows == null || (section != 1 && section != 2)) return;
        for (int i = 0; i < Math.min(rows.length(), 10); ++i) {
            JSONObject row = rows.optJSONObject(i);
            String path = row == null ? "" : row.optString("icon");
            if (!path.isEmpty()) prefetch.accept(path);
        }
    }

    private void setActive(boolean value) {
        if (active == value) return;
        active = value;
        if (active) display.clearFlags(WindowManager.LayoutParams.FLAG_NOT_TOUCHABLE);
        else display.addFlags(WindowManager.LayoutParams.FLAG_NOT_TOUCHABLE);
    }

    private void renderConfirmation(JSONObject state) {
        int modal = state.optInt("modal");
        JSONArray answers = state.optJSONArray("answers");
        if (modal == 0 || answers == null || answers.length() == 0) {
            removeConfirmation();
            return;
        }
        int layout = Math.max(0, Math.min(CONFIRM.length - 1, state.optInt("layout")));
        String title = state.optString("prompt");
        int amount = state.optInt("amount");
        int generation = state.optInt("generation");
        String signature = modal + ":" + layout + ":" + generation + ":" + title + ":" + amount + ":" + answers;
        if (signature.equals(currentConfirmation)) return;
        removeConfirmation();
        upper = owner.findViewById(android.R.id.content);
        if (upper == null) return;
        currentConfirmation = signature;
        confirmation = new LinearLayout(owner);
        confirmation.setOrientation(LinearLayout.VERTICAL);
        confirmation.setPadding(dp(10), dp(6), dp(10), dp(6));
        confirmation.setGravity(Gravity.CENTER_HORIZONTAL);
        confirmation.setBackground(appearance.surface(owner));
        TextView prompt = new TextView(owner);
        prompt.setText(Html.fromHtml(title, Html.FROM_HTML_MODE_COMPACT).toString().trim());
        prompt.setTypeface(Typeface.SERIF);
        prompt.setTextColor(appearance.color(owner, R.color.launcher_ink));
        prompt.setGravity(Gravity.CENTER);
        prompt.setMaxWidth(dp(540));
        confirmation.addView(prompt);
        actions = new LinearLayout(owner);
        actions.setGravity(Gravity.CENTER);
        HorizontalScrollView actionScroll = new HorizontalScrollView(owner);
        actionScroll.setHorizontalScrollBarEnabled(false);
        actionScroll.addView(actions);
        confirmation.addView(actionScroll);

        if (modal == 0x3F8) {
            addButton("−", () -> request(QUANTITY, -1, generation, true));
            TextView quantity = new TextView(owner);
            quantity.setText(Integer.toString(amount));
            quantity.setTextColor(appearance.color(owner, R.color.launcher_ink));
            quantity.setPadding(dp(8), 0, dp(8), 0);
            actions.addView(quantity);
            addButton("+", () -> request(QUANTITY, 1, generation, true));
        }
        for (int i = 0; i < answers.length(); ++i) {
            int index = i;
            String legend = i == 0 ? CONFIRM[layout] : i == answers.length() - 1 ? BACK[layout] : "";
            String label = answers.optString(i);
            if (label.isEmpty()) label = i == 0 ? "OK" : "Cancel";
            addButton(withLegend(legend, label), () -> request(ANSWER, index, generation, true));
        }

        FrameLayout.LayoutParams placement = new FrameLayout.LayoutParams(
                ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT, Gravity.BOTTOM | Gravity.CENTER_HORIZONTAL);
        placement.setMargins(dp(20), 0, dp(20), dp(18));
        upper.addView(confirmation, placement);
    }

    private void removeConfirmation() {
        if (upper != null && confirmation != null) upper.removeView(confirmation);
        actions = null;
        confirmation = null;
        upper = null;
        currentConfirmation = "";
    }

    private void addButton(String label, Runnable onClick) {
        Button button = new Button(owner);
        button.setText(label);
        appearance.styleButton(button, false);
        button.setTypeface(Typeface.SERIF);
        button.setAllCaps(false);
        button.setOnClickListener(v -> onClick.run());
        LinearLayout.LayoutParams placement = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        placement.setMargins(dp(4), dp(4), dp(4), 0);
        actions.addView(button, placement);
    }

    private int dp(int value) {
        return Math.round(owner.getResources().getDisplayMetrics().density * value);
    }

    private static String withLegend(String legend, String label) {
        return legend.isEmpty() ? label : legend + "  " + label;
    }

    static WebResourceResponse texture(Uri uri, HudIconLoader assets) {
        String path = uri.getEncodedPath();
        if (!"https".equals(uri.getScheme()) || !"obui.invalid".equals(uri.getHost()) || uri.getPort() != -1
                || path == null) return null;
        if (path.startsWith(LOCAL_MAP_PREFIX)) {
            try {
                int version = Integer.parseInt(path.substring(LOCAL_MAP_PREFIX.length()));
                byte[] png = localMap(assets, version);
                if (png != null) return new WebResourceResponse("image/png", null, new ByteArrayInputStream(png));
            } catch (NumberFormatException ignored) {
            }
            return new WebResourceResponse("image/png", null, null);
        }
        if (!path.startsWith(TEXTURE_PREFIX)) return null;
        byte[] png = assets.loadPng(Uri.decode(path.substring(TEXTURE_PREFIX.length())));
        if (png.length == 0) return new WebResourceResponse("image/png", null, null);
        return new WebResourceResponse("image/png", null, new ByteArrayInputStream(png));
    }

    static byte[] localMap(HudIconLoader assets, int revision) {
        return assets.loadLocalMap(revision, DuoJournal::readLocalMap);
    }

    private static native void enable(boolean active, boolean pausedMode, boolean disableNative);
    private static native void request(int operation, int value, int generation, boolean touch);
    private static native byte[] read(long[] revision, long previous);
    private static native int[] readLocalMap(int revision);
}
