package com.tj.oblivion;

import android.graphics.Rect;
import android.graphics.Typeface;
import android.graphics.drawable.ColorDrawable;
import android.view.View;
import android.view.ViewGroup;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import java.util.ArrayList;
import java.util.function.IntConsumer;

/** The primary settings page and the secondary presentation share this strip. */
final class LauncherTabs {
    private final LinearLayout strip, pages;
    private final ScrollView scroll;
    private final ObuiAppearance appearance;
    private final IntConsumer onSelect;
    private final ArrayList<Integer> titles = new ArrayList<>();
    private int current = -1;

    LauncherTabs(View panel, ObuiAppearance appearance, IntConsumer onSelect) {
        this.appearance = appearance;
        this.onSelect = onSelect;
        strip = panel.findViewById(R.id.launcher_tabs);
        View header = panel.findViewById(R.id.launcher_settings_header);
        header.setBackground(appearance.tabHeader(header.getContext()));
        pages = panel.findViewById(R.id.launcher_sections);
        scroll = panel.findViewById(R.id.launcher_settings_scroll);
        panel.setTag(R.id.launcher_tabs, this);
    }

    LinearLayout add(int title) {
        int index = titles.size();
        titles.add(title);
        Button tab = new Button(strip.getContext());
        tab.setText(title);
        tab.setAllCaps(false);
        tab.setSingleLine(true);
        tab.setTextSize(17);
        tab.setStateListAnimator(null);
        tab.setMinWidth(0);
        tab.setMinimumWidth(0);
        tab.setBackgroundTintList(null);
        int pad = dp(13);
        tab.setPadding(pad, 0, pad, 0);
        tab.setOnClickListener(v -> select(index));
        strip.addView(tab, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, dp(50), 1));
        LinearLayout page = new LinearLayout(pages.getContext());
        page.setOrientation(LinearLayout.VERTICAL);
        page.setVisibility(View.GONE);
        pages.addView(page, ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        return page;
    }

    private int dp(int value) {
        return Math.round(strip.getResources().getDisplayMetrics().density * value);
    }

    Button button(int title) { return (Button) strip.getChildAt(titles.indexOf(title)); }
    View active() { return current >= 0 ? strip.getChildAt(current) : null; }
    boolean isTab(View view) { return view != null && view.getParent() == strip; }

    void restore(int title) {
        int index = titles.indexOf(title);
        select(index >= 0 && strip.getChildAt(index).isEnabled() ? index : 0);
    }

    View step(int direction) {
        for (int i = current + direction; i >= 0 && i < titles.size(); i += direction) {
            if (!strip.getChildAt(i).isEnabled()) continue;
            select(i);
            break;
        }
        return active();
    }

    private void select(int index) {
        if (index == current || !strip.getChildAt(index).isEnabled()) return;
        current = index;
        for (int i = 0; i < titles.size(); ++i) {
            boolean active = i == index;
            Button tab = (Button) strip.getChildAt(i);
            tab.setSelected(active);
            tab.setBackground(appearance.ripple(tab.getContext(),
                    active ? appearance.tabSelection(tab.getContext()) : null));
            tab.setTypeface(Typeface.SERIF, active ? Typeface.BOLD : Typeface.NORMAL);
            int color = appearance.color(tab.getContext(), active ? R.color.launcher_accent : R.color.launcher_ink);
            tab.setTextColor(color);
            ColorDrawable rule = new ColorDrawable(active ? color : 0);
            rule.setBounds(0, 0, dp(44), dp(3));
            tab.setCompoundDrawables(null, null, null, rule);
            pages.getChildAt(i).setVisibility(active ? View.VISIBLE : View.GONE);
        }
        scroll.scrollTo(0, 0);
        View tab = active();
        tab.post(() -> tab.requestRectangleOnScreen(new Rect(0, 0, tab.getWidth(), tab.getHeight()), true));
        onSelect.accept(titles.get(index));
    }
}
