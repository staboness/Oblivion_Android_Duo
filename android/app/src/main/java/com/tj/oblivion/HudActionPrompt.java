package com.tj.oblivion;

import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.Typeface;
import android.view.View;
import android.view.ViewGroup;
import android.widget.FrameLayout;

/** Draw-only primary-display layer. The game still owns all labels and hit areas. */
final class HudActionPrompt extends View {
    private static final int SWITCH = 2, PLAYSTATION = 3;
    private static final String[] XBOX_KEYS = {"A", "B", "X", "LB", "RB", "Y"};
    private static final String[] SWITCH_KEYS = {"B", "A", "Y", "L", "R", "X"};
    private static final int INK_BUTTON = 0xFF39312B;
    private static final int[] ENAMEL = {0xFF265431, 0xFF8A3227, 0xFF244D76, INK_BUTTON, INK_BUTTON, 0xFF91621C};
    private static final int INK = 0xFF2A170B, IVORY = 0xFFFFF1CC;
    private static final Typeface SERIF = Typeface.create(Typeface.SERIF, Typeface.BOLD);

    private final OblivionActivity owner;
    private final boolean emulator;
    private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Path symbol = new Path();
    // Three pairs of menu centres, seven editor values, LB/RB/Y, viewport LTRB, reticle X and bottom.
    private static final int VIEWPORT = 19, RETICLE = VIEWPORT + 4;
    static final int HINTS = RETICLE + 2;
    private final float[] centres = new float[HINTS];
    private final GamepadPanel gamepad;
    private String verb = "";
    private int layout;

    HudActionPrompt(OblivionActivity owner, ObuiAppearance appearance) {
        super(owner);
        this.owner = owner;
        gamepad = new GamepadPanel(owner, appearance);
        emulator = owner.getIntent().getBooleanExtra(OblivionActivity.EXTRA_EMULATOR_INPUT, false);
        setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_NO);
        setFocusable(false);
        setClickable(false);
        paint.setTextAlign(Paint.Align.CENTER);
    }

    void render(boolean ready, String action, float[] values) {
        boolean changed = layout != (int) values[9] || !action.equals(verb);
        layout = (int) values[9];
        verb = action;
        boolean visible = !verb.isEmpty();
        for (int i = 0; i < centres.length; i++) {
            float v = ready ? values[10 + i] : 0;
            changed |= centres[i] != v;
            centres[i] = v;
            visible |= i < VIEWPORT && v != 0;
        }
        if (!visible) {
            setVisibility(GONE);
            return;
        }
        if (getParent() == null) {
            FrameLayout root = owner.findViewById(android.R.id.content);
            root.addView(this, ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT);
        }
        setVisibility(VISIBLE);
        if (changed) invalidate();
    }

    @Override protected void onDraw(Canvas canvas) {
        if (centres[6] > 0) {
            gamepad.draw(canvas, getWidth(), getHeight(), centres, this::badge);
            return;
        }
        float left = centres[VIEWPORT] * getWidth(), top = centres[VIEWPORT+1] * getHeight();
        float w = centres[VIEWPORT+2] * getWidth() - left;
        float h = centres[VIEWPORT+3] * getHeight() - top;
        if (!(w > 0 && h > 0)) return;
        int saved = canvas.save();
        canvas.translate(left, top);
        canvas.clipRect(0, 0, w, h);
        for (int i = 0; i < XBOX_KEYS.length; i++) {
            int offset = 2*i + (i >= 3 ? 7 : 0);
            float x = centres[offset], y = centres[offset + 1];
            if (x == 0 || y <= 0) continue;
            if (i == 3 || i == 4) shoulder(canvas, i, w*Math.abs(x), h*y, h*.022f, x < 0);
            else badge(canvas, i, w*x, h*y, h*.022f);
        }
        if (!verb.isEmpty()) drawAction(canvas, w, h);
        canvas.restoreToCount(saved);
    }

    private void drawAction(Canvas canvas, float w, float h) {
        float radius = h*.025f, size = h*.04f;
        float cy = h * (centres[RETICLE+1] + .011f) + radius;
        paint.setTextSize(size);
        paint.setTypeface(SERIF);
        String label = emulator ? "Space  " + verb : verb;
        float width = paint.measureText(label);
        if (width > .82f*w) {
            paint.setTextSize(size*.82f*w/width);
            width = paint.measureText(label);
        }
        float mid = w*centres[RETICLE] + (emulator ? 0 : radius*1.25f);
        paint.setStyle(Paint.Style.FILL);
        boolean crime = "Steal".equalsIgnoreCase(verb);
        paint.setColor(IVORY);
        paint.setShadowLayer(size*.13f, 0, size*.055f, Color.BLACK);
        if (crime) {
            paint.setStyle(Paint.Style.STROKE);
            paint.setStrokeWidth(size*.075f);
            paint.setColor(0xFF3D0C08);
            canvas.drawText(label, mid, cy - (paint.ascent()+paint.descent())*.5f, paint);
            paint.setStyle(Paint.Style.FILL);
            paint.setColor(0xFFFF5042);
        }
        canvas.drawText(label, mid, cy - (paint.ascent()+paint.descent())*.5f, paint);
        paint.clearShadowLayer();
        if (!emulator) badge(canvas, 0, mid - width*.5f - radius*1.5f, cy, radius);
    }

    private void shoulder(Canvas canvas, int slot, float x, float y, float r, boolean current) {
        float half = 1.65f * r;
        String label = layout == PLAYSTATION ? (slot == 3 ? "L1" : "R1")
                : (layout == SWITCH ? SWITCH_KEYS : XBOX_KEYS)[slot];
        paint.setStyle(Paint.Style.FILL);
        paint.setColor(INK);
        canvas.drawRoundRect(x-half, y-r, x+half, y+r, .55f*r, .55f*r, paint);
        paint.setColor(current ? 0xFFAA9270 : 0xFFF2D398);
        canvas.drawRoundRect(x-half+.09f*r, y-.91f*r, x+half-.09f*r, y+.91f*r, .48f*r, .48f*r, paint);
        paint.setColor(INK_BUTTON);
        canvas.drawRoundRect(x-half+.2f*r, y-.8f*r, x+half-.2f*r, y+.8f*r, .4f*r, .4f*r, paint);
        paint.setColor(current ? 0xFFB7A58B : IVORY);
        paint.setTypeface(Typeface.DEFAULT_BOLD);
        paint.setTextSize(r*1.14f);
        canvas.drawText(label, x, y - (paint.ascent()+paint.descent())*.5f, paint);
    }

    private void badge(Canvas canvas, int slot, float x, float y, float r) {
        paint.setStyle(Paint.Style.FILL);
        paint.setColor(INK);
        canvas.drawCircle(x, y, r, paint);
        paint.setColor(0xFFF2D398);
        canvas.drawCircle(x, y, r*.92f, paint);
        paint.setColor(layout == SWITCH || layout == PLAYSTATION ? INK_BUTTON : ENAMEL[slot]);
        canvas.drawCircle(x, y, r*.82f, paint);
        paint.setColor(0x20FFFFFF);
        canvas.drawOval(x-r*.58f, y-r*.72f, x+r*.58f, y-r*.15f, paint);
        paint.setColor(IVORY);
        if (layout == PLAYSTATION) {
            // Draw geometry so missing font glyphs cannot turn into tofu boxes.
            paint.setStyle(Paint.Style.STROKE);
            paint.setStrokeWidth(r*.13f);
            float a = r*.42f;
            if (slot == 0) {
                symbol.rewind();
                symbol.moveTo(x-a, y-a);
                symbol.lineTo(x+a, y+a);
                symbol.moveTo(x-a, y+a);
                symbol.lineTo(x+a, y-a);
                canvas.drawPath(symbol, paint);
            } else if (slot == 1) canvas.drawCircle(x, y, r*.51f, paint);
            else if (slot == 2) canvas.drawRect(x-a, y-a, x+a, y+a, paint);
            else {
                symbol.rewind();
                symbol.moveTo(x, y-r*.55f);
                symbol.lineTo(x+r*.55f, y+a);
                symbol.lineTo(x-r*.55f, y+a);
                symbol.close();
                canvas.drawPath(symbol, paint);
            }
            paint.setStyle(Paint.Style.FILL);
        } else {
            paint.setTypeface(Typeface.DEFAULT_BOLD);
            paint.setTextSize(r*1.25f);
            String key = (layout == SWITCH ? SWITCH_KEYS : XBOX_KEYS)[slot];
            canvas.drawText(key, x, y - (paint.ascent()+paint.descent())*.5f, paint);
        }
    }

    void close() {
        if (getParent() instanceof ViewGroup) ((ViewGroup) getParent()).removeView(this);
    }
}
