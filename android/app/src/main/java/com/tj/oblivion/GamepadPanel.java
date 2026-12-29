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
            "Look sensitivity X", "Look sensitivity Y", "Right stick dead zone", "Invert Y", "Run threshold"
    };
    private static final String[] ACTIONS = {"Save", "Cancel", "PC controls"};
    private static final Typeface TITLE = Typeface.create(Typeface.SERIF, Typeface.BOLD);
    private final Paint pen = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final int ink, accent, muted;
    private final Drawable paper;

    GamepadPanel(Context context, ObuiAppearance appearance) {
        ink = appearance.color(context, R.color.launcher_ink);
        accent = appearance.color(context, R.color.launcher_accent);
        muted = appearance.color(context, R.color.launcher_muted);
        paper = appearance.backdrop(context);
    }

    private void label(Canvas canvas, String text, float x, float y, int size, int color, Paint.Align align) {
        pen.setTextAlign(align);
        pen.setColor(color);
        pen.setTextSize(size);
        canvas.drawText(text, x, y - (pen.ascent() + pen.descent()) / 2, pen);
    }

    void draw(Canvas canvas, float w, float h, float[] state, Badge badge) {
        canvas.save();
        canvas.translate(w / 2, h / 2);
        float scale = Math.min(w / 1010f, h / 960f);
        canvas.scale(scale, scale);
        int row = (int) state[6] - 1;
        pen.setTypeface(TITLE);
        if (row < 0) {
            paper.setBounds(-132, 254, 132, 324);
            paper.draw(canvas);
            badge.draw(canvas, 2, -89, 289, 22);
            label(canvas, "Gamepad", 25, 289, 32, ink, Paint.Align.CENTER);
            canvas.restore();
            return;
        }
        canvas.drawColor(0x9A130B04);
        paper.setBounds(-458, -360, 458, 360);
        paper.draw(canvas);
        label(canvas, "Gamepad", 0, -297, 50, accent, Paint.Align.CENTER);
        pen.setTypeface(Typeface.SERIF);
        pen.setColor(muted);
        canvas.drawLine(-405, -247, 405, -247, pen);
        canvas.drawLine(-405, 240, 405, 240, pen);
        for (int i = 0; i < ROWS.length; ++i) {
            float y = -192 + i * 87;
            boolean selected = i == row;
            if (selected) {
                pen.setColor((accent & 0xFFFFFF) | 0x18000000);
                canvas.drawRect(-408, y-38, 408, y+38, pen);
                label(canvas, "◆", -381, y, 22, accent, Paint.Align.CENTER);
            }
            int color = selected ? accent : ink;
            pen.setTypeface(selected ? TITLE : Typeface.SERIF);
            label(canvas, ROWS[i], -347, y, 34, color, Paint.Align.LEFT);
            int value = (int) state[7 + i];
            String text = i == 3 ? (value == 1 ? "On" : "Off") : value + "%";
            label(canvas, text, 277, y, 36, color, Paint.Align.CENTER);
            if (selected) {
                label(canvas, "‹", 168, y, 52, color, Paint.Align.CENTER);
                label(canvas, "›", 386, y, 52, color, Paint.Align.CENTER);
            }
        }
        pen.setTypeface(Typeface.SERIF);
        label(canvas, state[12] != 0 ? "Could not save settings" : "D-pad or left stick to adjust",
                0, 204, 27, state[12] != 0 ? accent : muted, Paint.Align.CENTER);
        for (int i = 0; i < ACTIONS.length; ++i) {
            float x = -355 + i * 256;
            badge.draw(canvas, i, x, 295, 23);
            label(canvas, ACTIONS[i], x + 36, 295, 32, ink, Paint.Align.LEFT);
        }
        canvas.restore();
    }
}
