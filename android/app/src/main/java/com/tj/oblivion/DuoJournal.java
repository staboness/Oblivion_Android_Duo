package com.tj.oblivion;

import android.net.Uri;
import android.util.Log;
import android.webkit.WebMessage;
import android.webkit.WebMessagePort;
import android.webkit.WebResourceResponse;
import android.webkit.WebView;
import android.widget.FrameLayout;
import java.io.ByteArrayInputStream;
import java.io.File;
import java.util.function.Consumer;
import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

final class DuoJournal {
    private static final Uri ORIGIN = Uri.parse("https://obui.invalid");
    private static final String TEXTURE_PREFIX = "/journal-texture/";
    private static final String LOCAL_MAP_PREFIX = "/journal-local/";
    private static final int INSPECT_ROW = 4, CLOSE = 5, ANSWER = 7, DROP_ROW = 8, QUANTITY = 9;
    private static final String[] CONFIRM = {"", "A", "B", "×", ""};
    private static final String[] BACK = {"", "B", "A", "○", ""};

    private final OblivionActivity owner;
    private final boolean profile;
    private final WebView web;
    private final ObuiAppearance appearance;
    private final CheatMenu cheats;
    private final Consumer<String> prefetch;
    private final Consumer<Integer> prefetchLocalMap;
    private int prefetchedMapRevision;
    private int prefetchedGeneration = -1;
    private final long[] revision = {-1};
    private JournalConfirmation confirmation;
    private WebMessagePort port;
    private final DuoJournalMode mode;
    private final boolean disableNative;
    private boolean running, incrementalMap;
    private boolean active;
    private boolean blocked;
    private boolean loot;
    private String currentConfirmation = "";

    DuoJournal(OblivionActivity owner, WebView web, ObuiAppearance appearance, File gameFolder,
               Consumer<String> prefetch, Consumer<Integer> prefetchLocalMap) {
        this.owner = owner;
        profile = owner.getIntent().getBooleanExtra(OblivionActivity.EXTRA_FRAME_STATS, false);
        mode = DuoJournalMode.fromId(owner.getIntent().getIntExtra(OblivionActivity.EXTRA_JOURNAL_MODE,
                DuoJournalMode.LIVE.id));
        disableNative = mode.allowsDisableNative() && owner.getIntent().getBooleanExtra(
                OblivionActivity.EXTRA_DISABLE_NATIVE_JOURNAL, false);
        this.web = web;
        this.appearance = appearance;
        cheats = new CheatMenu(web, appearance, gameFolder, owner.gameText());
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
                    if (loot && operation != 2 && operation != INSPECT_ROW) return;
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
        web.evaluateJavascript("typeof window.updateDuoMapPlayer === 'function'",
                supported -> incrementalMap = "true".equals(supported));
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
        active = false;
    }

    void poll() {
        if (!running) return;
        cheats.poll();
        byte[] bytes = read(revision, revision[0], incrementalMap);
        if (bytes == null) return;
        long start = profile ? System.nanoTime() : 0;
        try {
            JSONObject state = new JSONObject(new String(bytes, owner.gameText().charset));
            if (state.has("movePlayer")) {
                web.evaluateJavascript("window.updateDuoMapPlayer(" + state + ")", null);
                return;
            }
            active = state.has("section");
            if (active) state.put("live", mode == DuoJournalMode.LIVE);
            loot = state.optBoolean("loot");
            blocked = state.optInt("modal") != 0;
            if (!active || blocked || loot) cheats.close();
            prefetchIcons(state);
            web.evaluateJavascript("window.renderDuoJournal(" + state + ")", null);
            renderConfirmation(state);
        } catch (JSONException e) {
            Log.w("DuoJournal", "Invalid engine journal snapshot", e);
        } finally {
            if (profile) OblivionHud.postTime(true, System.nanoTime() - start);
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

    boolean isActive() { return active; }
    boolean isEditing() { return cheats.visible(); }

    private void renderConfirmation(JSONObject state) {
        int modal = state.optInt("modal");
        JSONArray answers = state.optJSONArray("answers");
        if (modal == 0 || answers == null || answers.length() == 0) {
            removeConfirmation();
            return;
        }
        boolean travel = state.optBoolean("travel");
        int layout = Math.max(0, Math.min(CONFIRM.length - 1,
                state.optInt(travel ? "padLayout" : "layout")));
        String title = state.optString("prompt");
        if (travel) title = owner.words().travel(title);
        int amount = state.optInt("amount");
        int generation = state.optInt("generation");
        String signature = travel + ":" + modal + ":" + layout + ":" + generation + ":" + title + ":" + amount + ":" + answers;
        if (signature.equals(currentConfirmation)) return;
        removeConfirmation();
        FrameLayout host = travel ? (FrameLayout) web.getParent() : owner.findViewById(android.R.id.content);
        if (host == null) return;
        currentConfirmation = signature;
        confirmation = new JournalConfirmation(host, appearance, travel, title);
        if (modal == 0x3F8) {
            confirmation.button("−", () -> request(QUANTITY, -1, generation, true));
            confirmation.quantity(amount);
            confirmation.button("+", () -> request(QUANTITY, 1, generation, true));
        }
        for (int i = 0; i < answers.length(); ++i) {
            int index = i;
            String legend = i == 0 ? CONFIRM[layout] : i == answers.length() - 1 ? BACK[layout] : "";
            String label = answers.optString(i);
            if (label.isEmpty()) label = travel ? (i == 0 ? "Yes" : "No") : (i == 0 ? "OK" : "Cancel");
            confirmation.button(owner.words().text(label), legend, layout, i == 0, () -> request(ANSWER, index, generation, true));
        }
    }

    private void removeConfirmation() {
        if (confirmation != null) confirmation.close();
        confirmation = null;
        currentConfirmation = "";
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
    private static native byte[] read(long[] revision, long previous, boolean incremental);
    private static native int[] readLocalMap(int revision);
}
