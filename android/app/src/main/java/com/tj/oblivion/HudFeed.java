package com.tj.oblivion;

import android.os.Handler;
import android.os.Looper;
import java.util.Collections;

/** One native snapshot consumer per game, even when a display detaches mid-menu. */
final class HudFeed implements Runnable {
    private static final int READY = HudActionPrompt.HEADER + HudActionPrompt.HINTS;
    final float[] values = new float[READY + 2];
    private final byte[][] fields = new byte[7][];
    private final byte[][] decoded = new byte[fields.length][];
    private final String[] strings = new String[fields.length];
    private final Handler ui = new Handler(Looper.getMainLooper());
    private final OblivionActivity owner;
    private final HudActionPrompt prompt;
    private long revision = -1;
    long webRevision;
    boolean ready;

    HudFeed(OblivionActivity owner, ObuiPack pack) {
        this.owner = owner;
        prompt = new HudActionPrompt(owner, pack == null
                ? new ObuiAppearance(Collections.emptyMap()) : pack.appearance);
        OblivionHud.observe(true);
        ui.post(this);
    }

    @Override public void run() {
        long version = OblivionHud.readSnapshot(values, fields, revision);
        if (version != revision) {
            boolean player = version > 0 && values[READY] != 0;
            prompt.render(version > 0, player ? text(5) : "", values);
            if (player != ready || (player && values[READY + 1] != 0)) ++webRevision;
            ready = player;
            revision = version;
        }
        owner.updateLowerHud(this);
        ui.postDelayed(this, 50);
    }

    String text(int index) {
        if (fields[index] == null) return "";
        if (fields[index] != decoded[index]) {
            strings[index] = new String(fields[index], owner.gameText().charset);
            decoded[index] = fields[index];
        }
        return strings[index];
    }

    void stop() {
        ui.removeCallbacks(this);
        prompt.close();
        OblivionHud.observe(false);
    }
}
