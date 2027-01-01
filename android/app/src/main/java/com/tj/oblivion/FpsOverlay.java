package com.tj.oblivion;

import android.graphics.Color;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.text.TextUtils;
import android.view.Gravity;
import android.view.ViewGroup;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.TextView;
import java.util.Locale;

/** One non-interactive readout on the game display. No per-frame JNI or logging. */
final class FpsOverlay extends LinearLayout implements Runnable {
    static final String ENABLED = "show_game_fps";
    private static native long presentedFrames();

    private final FrameRate rate = new FrameRate();
    private final TextView numbers, driver;
    private final String system;
    private final Locale locale;

    FpsOverlay(OblivionActivity owner) {
        super(owner);
        locale = Locale.forLanguageTag(owner.gameText().language);
        system = UiWords.localized(owner, owner.gameText().language).getString(R.string.driver_system);
        setOrientation(VERTICAL);
        setGravity(Gravity.END);
        setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_NO_HIDE_DESCENDANTS);
        setClickable(false);
        setFocusable(false);
        GradientDrawable paper = new GradientDrawable();
        paper.setColor(0xCA1A140D);
        paper.setCornerRadius(dp(5));
        paper.setStroke(Math.max(1, dp(0.6f)), 0xA6CDAD77);
        setBackground(paper);
        setPadding(dp(8), dp(4), dp(8), dp(4));
        numbers = label(13, Color.rgb(255, 242, 207));
        numbers.setTypeface(Typeface.MONOSPACE, Typeface.BOLD);
        driver = label(11, Color.rgb(222, 194, 146));
        driver.setMaxWidth(dp(185));
        driver.setEllipsize(TextUtils.TruncateAt.END);
        setVisibility(INVISIBLE);
        FrameLayout root = owner.findViewById(android.R.id.content);
        FrameLayout.LayoutParams lp = new FrameLayout.LayoutParams(
                LayoutParams.WRAP_CONTENT, LayoutParams.WRAP_CONTENT, Gravity.TOP | Gravity.END);
        lp.setMargins(dp(10), dp(9), dp(10), 0);
        root.addView(this, lp);
        rate.sample(System.nanoTime(), presentedFrames());
        postDelayed(this, 1000);
    }

    private int dp(float value) { return Math.round(value * getResources().getDisplayMetrics().density); }

    private TextView label(int size, int color) {
        TextView text = new TextView(getContext());
        text.setTextSize(size);
        text.setSingleLine(true);
        text.setTextColor(color);
        text.setIncludeFontPadding(false);
        addView(text);
        return text;
    }

    @Override public void run() {
        long count = presentedFrames();
        if (rate.sample(System.nanoTime(), count) && count > 0) {
            numbers.setText(rate.fps() > 0
                    ? String.format(locale, "%.1f FPS · %.1f ms", rate.fps(), rate.milliseconds())
                    : "0 FPS · — ms");
            String active = DriverRuntime.activeName();
            driver.setText(active == null ? system : active);
            setVisibility(VISIBLE);
        } else {
            setVisibility(INVISIBLE);
        }
        postDelayed(this, 1000);
    }

    void close() {
        removeCallbacks(this);
        if (getParent() instanceof ViewGroup) ((ViewGroup) getParent()).removeView(this);
    }
}
