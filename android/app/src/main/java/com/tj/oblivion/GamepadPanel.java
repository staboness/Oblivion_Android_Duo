package com.tj.oblivion;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Typeface;
import android.graphics.drawable.Drawable;

/** Primary-screen presentation. Native menu navigation owns the draft and persistence. */
final class GamepadPanel {
    interface Badge {
        void draw(Canvas canvas, int slot, float x, float y, float radius);
    }

    private static final String[] ROWS = {
            "Mouse sensitivity", "Vertical scale", "Right stick dead zone", "Invert Y", "Run threshold",
            "Button mapping"
    };
    // Same order as oblivion_pad::Action.
    private static final String[] BINDABLE = {
            "Activate", "Journal", "Ready weapon", "Jump", "Grab", "Cast spell", "Block", "Attack",
            "Sneak", "Change view", "Wait", "Pause", "Hotkey 1", "Hotkey 2", "Hotkey 3", "Hotkey 4"
    };
    static final int ACTION_COUNT = BINDABLE.length;
    private static final int VISIBLE_ROWS = 7;
    private static final Typeface TITLE = Typeface.create(Typeface.SERIF, Typeface.BOLD);
    private final Paint pen = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final int ink, accent, muted;
    private final Drawable paper;

    private final UiWords words;

    GamepadPanel(OblivionActivity context, ObuiAppearance appearance) {
        words = context.words();
        ink = appearance.color(context, R.color.launcher_ink);
        accent = appearance.color(context, R.color.launcher_accent);
        muted = appearance.color(context, R.color.launcher_muted);
        paper = appearance.backdrop(context);
    }

    private void label(Canvas canvas, String text, float x, float y, int size, int color, Paint.Align align) {
        pen.setTextAlign(align);
        pen.setColor(color);
        text = text.startsWith("Hotkey ") ? words.text("Hotkey") + text.substring(6) : words.text(text);
        pen.setTextSize(size);
        float available = align == Paint.Align.CENTER ? (x == 0 ? 790 : 230)
                : x == -347 ? 475 : y == 315 ? (x < -300 || x < -100 && x > -200 ? 125 : 176) : 790;
        float width = pen.measureText(text);
        if (width > available) pen.setTextSize(size * available / width);
        canvas.drawText(text, x, y - (pen.ascent() + pen.descent()) / 2, pen);
    }

    private void entry(Canvas canvas, String title, float y, boolean selected, float halfHeight) {
        if (selected) {
            pen.setColor((accent & 0xFFFFFF) | 0x18000000);
            canvas.drawRect(-408, y-halfHeight, 408, y+halfHeight, pen);
            label(canvas, "◆", -381, y, 22, accent, Paint.Align.CENTER);
        }
        pen.setTypeface(selected ? TITLE : Typeface.SERIF);
        label(canvas, title, -347, y, 34, selected ? accent : ink, Paint.Align.LEFT);
    }

    private void action(Canvas canvas, Badge badge, int key, String title, float left) {
        badge.draw(canvas, key, left, 315, 22);
        label(canvas, title, left + 33, 315, 29, ink, Paint.Align.LEFT);
    }

    private void settings(Canvas canvas, int row, float[] state, Badge badge) {
        for (int i = 0; i < ROWS.length; ++i) {
            float y = -200 + i * 75;
            boolean selected = i == row;
            int color = selected ? accent : ink;
            entry(canvas, ROWS[i], y, selected, 34);
            if (i == ROWS.length - 1) {
                label(canvas, "›", 386, y, 52, color, Paint.Align.CENTER);
                continue;
            }
            int value = (int) state[7 + i];
            String text = i == 3 ? (value == 1 ? "On" : "Off") : value + "%";
            label(canvas, text, 277, y, 36, color, Paint.Align.CENTER);
            if (selected) {
                label(canvas, "‹", 168, y, 52, color, Paint.Align.CENTER);
                label(canvas, "›", 386, y, 52, color, Paint.Align.CENTER);
            }
        }
        pen.setTypeface(Typeface.SERIF);
        action(canvas, badge, 0, row == ROWS.length - 1 ? "Open" : "Save", -355);
        action(canvas, badge, 1, "Cancel", -99);
        action(canvas, badge, 2, "PC controls", 157);
    }

    private void mapping(Canvas canvas, int row, boolean listening, float[] state, Badge badge) {
        label(canvas, (row + 1) + " / " + ACTION_COUNT, 391, -307, 26, muted, Paint.Align.RIGHT);
        int start = Math.max(0, Math.min(row - VISIBLE_ROWS/2, ACTION_COUNT - VISIBLE_ROWS));
        for (int i = start; i < start + VISIBLE_ROWS; ++i) {
            float y = -207 + (i-start)*64;
            boolean selected = i == row;
            entry(canvas, BINDABLE[i], y, selected, 30);
            if (listening && selected)
                label(canvas, "Press a button", 268, y, 29, accent, Paint.Align.CENTER);
            else badge.draw(canvas, (int) state[HudActionPrompt.BINDINGS + i], 300, y, 23);
        }
        pen.setTypeface(Typeface.SERIF);
        if (listening) {
            label(canvas, "Wait 5 seconds to cancel", 0, 315, 30, ink, Paint.Align.CENTER);
        } else {
            action(canvas, badge, 0, "Bind", -360);
            action(canvas, badge, 1, "Back", -180);
            action(canvas, badge, 2, "Defaults", 0);
            action(canvas, badge, 5, "Save", 230);
        }
    }

    void draw(Canvas canvas, float w, float h, float[] state, Badge badge) {
        canvas.save();
        canvas.translate(w / 2, h / 2);
        float scale = Math.min(w / 1010f, h / 960f);
        canvas.scale(scale, scale);
        int row = (int) state[6] - 1;
        int page = (int) state[HudActionPrompt.EDITOR_PAGE];
        canvas.drawColor(0x9A130B04);
        paper.setBounds(-458, -380, 458, 380);
        paper.draw(canvas);
        pen.setTypeface(TITLE);
        label(canvas, page == 0 ? "Gamepad" : "Button mapping", 0, -307, 48, accent, Paint.Align.CENTER);
        pen.setTypeface(Typeface.SERIF);
        pen.setColor(muted);
        canvas.drawLine(-405, -250, 405, -250, pen);
        canvas.drawLine(-405, 224, 405, 224, pen);
        if (page == 0) settings(canvas, row, state, badge);
        else mapping(canvas, row, page == 2, state, badge);
        boolean error = state[12] != 0;
        String help = page != 0 ? "Gameplay only  ·  Assigning a button swaps actions"
                : row == 1 ? "Vertical speed relative to horizontal speed"
                : row == ROWS.length - 1 ? "Change controls for actions in the world"
                : "D-pad or left stick to adjust";
        label(canvas, error ? "Could not save settings" : help,
                0, 254, 26, error ? accent : muted, Paint.Align.CENTER);
        canvas.restore();
    }
}
