package com.tj.oblivion;

import android.content.Context;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewConfiguration;
import android.view.ViewParent;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.PopupMenu;
import android.widget.ScrollView;

import static com.tj.oblivion.LauncherActivity.dp;

/** A dedicated touch target keeps ordinary swipes on labels available for scrolling. */
@android.annotation.SuppressLint("ViewConstructor") // Built in code for an existing pair of row and list views.
final class PluginHandle extends Button {
    interface Move { void to(int position); }

    private final LinearLayout row, rows;
    private final Move move;
    private final int slop;
    private float startY, fingerY;
    private int startScroll;
    private boolean dragging;
    private ScrollView scroll;
    private final int[] location = new int[2];
    private final Runnable tick = this::drag;

    PluginHandle(LinearLayout rows, LinearLayout row, String name, Move move) {
        super(row.getContext());
        this.rows = rows;
        this.row = row;
        this.move = move;
        Context context = getContext();
        slop = ViewConfiguration.get(context).getScaledTouchSlop();
        setContentDescription(context.getString(R.string.launcher_plugins_reorder, name));
        setText("☰");
        setTextSize(20);
        setPadding(0, 0, 0, 0);
        setBackground(null);
        setClickable(true);
        row.addView(this, dp(context, 48), dp(context, 48));
    }

    @Override public boolean performClick() {
        super.performClick();
        PopupMenu popup = new PopupMenu(getContext(), this);
        popup.getMenu().add(R.string.launcher_plugins_up).setOnMenuItemClickListener(item -> { step(-1); return true; });
        popup.getMenu().add(R.string.launcher_plugins_down).setOnMenuItemClickListener(item -> { step(1); return true; });
        popup.show();
        return true;
    }

    void step(int direction) { move.to(rows.indexOfChild(row) + direction); }

    private void drag() {
        if (!dragging) return;
        if (scroll != null) {
            scroll.getLocationOnScreen(location);
            float y = fingerY - location[1];
            int edge = dp(getContext(), 38), delta = dp(getContext(), 6);
            if (y < edge || y > scroll.getHeight() - edge) {
                scroll.scrollBy(0, y < edge ? -delta : delta);
                postOnAnimation(tick);
            }
        }
        float dy = fingerY - startY + (scroll == null ? 0 : scroll.getScrollY() - startScroll);
        row.setTranslationY(Math.max(-row.getTop(), Math.min(rows.getHeight() - row.getBottom(), dy)));
    }

    private int destination() {
        float center = row.getY() + row.getHeight() * .5f;
        int to = 0;
        for (int i = 0; i < rows.getChildCount(); ++i) {
            View other = rows.getChildAt(i);
            if (other != row && center > other.getTop() + other.getHeight() * .5f) to++;
        }
        return to;
    }

    private void reset() {
        removeCallbacks(tick);
        row.setTranslationY(0);
        row.setTranslationZ(0);
        row.setAlpha(1f);
        dragging = false;
        scroll = null;
        row.setActivated(false);
        if (getParent() != null) getParent().requestDisallowInterceptTouchEvent(false);
    }

    @Override protected void onDetachedFromWindow() {
        if (dragging) reset();
        super.onDetachedFromWindow();
    }

    @Override public boolean onTouchEvent(MotionEvent event) {
        if (!isEnabled()) return false;
        switch (event.getActionMasked()) {
            case MotionEvent.ACTION_DOWN:
                getParent().requestDisallowInterceptTouchEvent(true);
                startY = fingerY = event.getRawY();
                for (ViewParent p = rows.getParent(); p != null; p = p.getParent()) {
                    if (p instanceof ScrollView) { scroll = (ScrollView) p; break; }
                }
                startScroll = scroll == null ? 0 : scroll.getScrollY();
                return true;
            case MotionEvent.ACTION_MOVE:
                fingerY = event.getRawY();
                if (Math.abs(fingerY - startY) > slop && !dragging) {
                    dragging = true;
                    row.setTranslationZ(dp(getContext(), 5));
                    row.setActivated(true);
                    row.setAlpha(.88f);
                }
                removeCallbacks(tick);
                drag();
                return true;
            case MotionEvent.ACTION_UP:
                if (dragging) {
                    int to = destination();
                    reset();
                    move.to(to);
                } else {
                    reset();
                    performClick();
                }
                return true;
            case MotionEvent.ACTION_CANCEL:
                reset();
                return true;
            default:
                return true;
        }
    }
}
