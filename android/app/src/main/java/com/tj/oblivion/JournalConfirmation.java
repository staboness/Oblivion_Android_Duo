package com.tj.oblivion;

import android.content.Context;
import android.graphics.Typeface;
import android.text.Html;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.widget.Button;
import android.widget.FrameLayout;
import android.widget.HorizontalScrollView;
import android.widget.LinearLayout;
import android.widget.TextView;

/** A view inside the existing window. No extra dialog window or gamepad focus. */
final class JournalConfirmation {
    private static final int WRAP = ViewGroup.LayoutParams.WRAP_CONTENT;
    private static final int FILL = ViewGroup.LayoutParams.MATCH_PARENT;
    private final FrameLayout host;
    private final Context context;
    private final View overlay;
    private final LinearLayout actions;
    private final ObuiAppearance appearance;
    private final boolean travel;
    private boolean sent;

    JournalConfirmation(FrameLayout host, ObuiAppearance appearance, boolean travel, String title) {
        this.host = host;
        this.context = host.getContext();
        this.appearance = appearance;
        this.travel = travel;
        LinearLayout paper = new LinearLayout(context);
        paper.setOrientation(LinearLayout.VERTICAL);
        paper.setGravity(Gravity.CENTER_HORIZONTAL);
        paper.setBackground(travel ? appearance.travelPaper(context) : appearance.surface(context));
        int horizontal = dp(travel ? 18 : 10), vertical = dp(travel ? 13 : 6);
        paper.setPadding(horizontal, vertical, horizontal, vertical);
        TextView prompt = text(Html.fromHtml(title, Html.FROM_HTML_MODE_COMPACT).toString().trim());
        prompt.setMaxWidth(dp(travel ? 310 : 540));
        if (travel) {
            prompt.setTextSize(17);
            prompt.setIncludeFontPadding(false);
        }
        paper.addView(prompt, WRAP, WRAP);
        if (travel) {
            View rule = new View(context);
            rule.setBackgroundColor(appearance.color(context, R.color.launcher_accent));
            rule.setAlpha(.5f);
            LinearLayout.LayoutParams line = new LinearLayout.LayoutParams(dp(104), dp(1));
            line.setMargins(0, dp(8), 0, dp(4));
            paper.addView(rule, line);
        }
        actions = new LinearLayout(context);
        actions.setGravity(Gravity.CENTER);
        HorizontalScrollView buttons = new HorizontalScrollView(context);
        buttons.setHorizontalScrollBarEnabled(false);
        buttons.addView(actions);
        paper.addView(buttons, WRAP, WRAP);
        if (travel) {
            FrameLayout scrim = new FrameLayout(context);
            scrim.setBackgroundColor(0x78201409);
            scrim.setClickable(true);
            scrim.setPadding(dp(12), dp(8), dp(12), dp(8));
            paper.setElevation(dp(8));
            scrim.addView(paper, new FrameLayout.LayoutParams(WRAP, WRAP, Gravity.CENTER));
            host.addView(scrim, new FrameLayout.LayoutParams(FILL, FILL));
            overlay = scrim;
        } else {
            FrameLayout.LayoutParams placement = new FrameLayout.LayoutParams(WRAP, WRAP, Gravity.BOTTOM | Gravity.CENTER_HORIZONTAL);
            placement.setMargins(dp(20), 0, dp(20), dp(18));
            host.addView(paper, placement);
            overlay = paper;
        }
    }

    private TextView text(String value) {
        TextView label = new TextView(context);
        label.setText(value);
        label.setTypeface(Typeface.SERIF);
        label.setTextColor(appearance.color(context, R.color.launcher_ink));
        label.setGravity(Gravity.CENTER);
        return label;
    }

    void quantity(int amount) {
        TextView label = text(Integer.toString(amount));
        label.setPadding(dp(8), 0, dp(8), 0);
        actions.addView(label);
    }

    void button(String label, Runnable onClick) {
        button(label, "", 0, false, onClick);
    }

    void button(String label, String legend, int layout, boolean confirm, Runnable onClick) {
        Button button = new Button(context);
        String description = legend.isEmpty() ? label : legend + "  " + label;
        button.setText(travel ? label : description);
        appearance.styleButton(button, false);
        button.setTypeface(Typeface.SERIF);
        button.setAllCaps(false);
        if (travel) {
            button.setStateListAnimator(null);
            button.setBackground(appearance.travelButton(context));
            button.setTextSize(16);
            button.setPadding(dp(11), 0, dp(11), 0);
            button.setMinWidth(dp(82));
            button.setMinimumWidth(dp(82));
            button.setMinHeight(dp(48));
            if (!legend.isEmpty()) {
                button.setContentDescription(description);
                button.setCompoundDrawablePadding(dp(7));
                button.setCompoundDrawablesRelative(
                        HudActionPrompt.answerBadge(context.getResources(), layout, confirm, dp(23)),
                        null, null, null);
            }
        }
        button.setOnClickListener(v -> {
            if (travel && sent) return;
            sent = true;
            onClick.run();
        });
        LinearLayout.LayoutParams placement = new LinearLayout.LayoutParams(WRAP, WRAP);
        placement.setMargins(dp(4), travel ? 0 : dp(4), dp(4), 0);
        actions.addView(button, placement);
    }

    void close() { host.removeView(overlay); }

    private int dp(int value) {
        return Math.round(context.getResources().getDisplayMetrics().density * value);
    }
}
