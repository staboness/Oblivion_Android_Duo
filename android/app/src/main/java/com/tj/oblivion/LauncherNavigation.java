package com.tj.oblivion;

import android.graphics.Rect;
import android.graphics.Color;
import android.graphics.drawable.ColorDrawable;
import android.view.InputDevice;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewGroup;
import android.widget.Button;
import android.widget.ListAdapter;
import android.widget.ListPopupWindow;
import android.widget.ListView;
import android.widget.Spinner;
import java.util.ArrayList;

/** One controller selection across the Activity and the secondary Presentation.
 * Android focus search cannot cross their window boundary. */
final class LauncherNavigation {
    private final ArrayList<View> targets = new ArrayList<>();
    private View home, settings, play, selected;
    private ObuiAppearance appearance;
    private ListPopupWindow choices;
    private int choice, axis;
    private long repeatAt;

    void bind(View home, View settings, View play, ObuiAppearance appearance) {
        if (this.settings != settings || this.appearance != appearance) clear();
        this.home = home;
        this.settings = settings;
        this.play = play;
        this.appearance = appearance;
        if (selected != null && !selected.isShown()) clear();
    }

    void clear() {
        if (choices != null) choices.dismiss();
        if (selected != null) selected.setForeground(null);
        selected = null;
        targets.clear();
        axis = 0;
    }

    private void collect(View view) {
        if (view == null || view.getVisibility() != View.VISIBLE || !view.isEnabled()) return;
        if (view instanceof Button || view instanceof Spinner) {
            targets.add(view);
        } else if (view instanceof ViewGroup) {
            ViewGroup group = (ViewGroup) view;
            for (int i = 0; i < group.getChildCount(); ++i) collect(group.getChildAt(i));
        }
    }

    private void highlight(View next) {
        if (selected != null) selected.setForeground(null);
        selected = next;
        next.setDefaultFocusHighlightEnabled(false);
        next.setForeground(appearance.focusRing(next.getContext()));
        next.requestFocus();
        next.requestRectangleOnScreen(new Rect(0, 0, next.getWidth(), next.getHeight()), true);
    }

    // Keep key delivery in the launcher even when the list is on display two.
    private void open(Spinner spinner) {
        if (spinner.getCount() == 0) return;
        ListPopupWindow list = new ListPopupWindow(spinner.getContext());
        list.setAnchorView(spinner);
        list.setWidth(spinner.getWidth());
        list.setAdapter((ListAdapter) spinner.getAdapter());
        list.setBackgroundDrawable(appearance.surface(spinner.getContext()));
        // A non-modal popup may have no window focus, so Android can hide
        // its normal selector. Keep the pending row checked independently.
        list.setListSelector(new ColorDrawable(Color.TRANSPARENT));
        list.setModal(false);
        list.setOnDismissListener(() -> {
            if (choices != list) return;
            choices = null;
            if (selected == spinner) spinner.setForeground(appearance.focusRing(spinner.getContext()));
        });
        list.setOnItemClickListener((parent, view, index, id) -> {
            list.dismiss();
            spinner.setSelection(index);
        });
        choices = list;
        spinner.setForeground(null);
        list.show();
        list.getListView().setChoiceMode(ListView.CHOICE_MODE_SINGLE);
        highlightChoice(spinner.getSelectedItemPosition());
    }

    private void highlightChoice(int index) {
        ListView rows = choices.getListView();
        choice = Math.max(0, Math.min(rows.getCount() - 1, index));
        rows.setItemChecked(choice, true);
        choices.setSelection(choice);
    }

    private boolean handle(int key) {
        boolean confirm = key == KeyEvent.KEYCODE_BUTTON_A || key == KeyEvent.KEYCODE_DPAD_CENTER
                || key == KeyEvent.KEYCODE_BUTTON_1 || key == KeyEvent.KEYCODE_ENTER;
        boolean back = key == KeyEvent.KEYCODE_BUTTON_B || key == KeyEvent.KEYCODE_BUTTON_2
                || key == KeyEvent.KEYCODE_BACK || key == KeyEvent.KEYCODE_ESCAPE;
        boolean left = key == KeyEvent.KEYCODE_DPAD_LEFT, right = key == KeyEvent.KEYCODE_DPAD_RIGHT;
        int step = left || key == KeyEvent.KEYCODE_DPAD_UP ? -1
                : right || key == KeyEvent.KEYCODE_DPAD_DOWN ? 1 : 0;
        LauncherTabs tabs = settings.isShown() ? (LauncherTabs) settings.getTag(R.id.launcher_tabs) : null;
        if (tabs != null && choices == null &&
                (key == KeyEvent.KEYCODE_BUTTON_L1 || key == KeyEvent.KEYCODE_BUTTON_R1)) {
            highlight(tabs.step(key == KeyEvent.KEYCODE_BUTTON_L1 ? -1 : 1));
            return true;
        }
        if (!confirm && !back && step == 0) return false;
        if (choices != null) {
            Spinner spinner = (Spinner) selected;
            if (step != 0) {
                highlightChoice(choice + step);
            } else {
                choices.dismiss();
                if (confirm) spinner.setSelection(choice);
            }
            return true;
        }
        targets.clear();
        if (home.isShown()) collect(home);
        if (settings.isShown()) collect(settings);
        if (targets.isEmpty()) return false;
        if (tabs != null && tabs.active() != null) {
            // The tab strip is one stop in the vertical traversal.
            targets.removeIf(view -> tabs.isTab(view) && view != tabs.active());
            if ((left || right) && tabs.isTab(selected)) {
                highlight(tabs.step(step));
                return true;
            }
        }
        if (back) {
            if (!targets.contains(play) || selected == null || selected == play) return false;
            highlight(play);
            return true;
        }
        if (!targets.contains(selected)) {
            highlight(targets.contains(play) ? play : targets.get(0));
            if (confirm) return true;
        }
        if ((left || right) && selected instanceof PluginHandle) {
            ((PluginHandle) selected).step(step);
        } else if (confirm) {
            if (selected instanceof Spinner) open((Spinner) selected);
            else selected.performClick();
        } else if ((left || right) && selected instanceof Spinner) {
            Spinner spinner = (Spinner) selected;
            int index = spinner.getSelectedItemPosition() + step;
            if (index >= 0 && index < spinner.getCount()) spinner.setSelection(index);
        } else {
            int index = targets.indexOf(selected) + step;
            if (index >= 0 && index < targets.size()) highlight(targets.get(index));
        }
        return true;
    }

    private int heldKey = KeyEvent.KEYCODE_UNKNOWN;
    boolean key(KeyEvent event) {
        if (home == null) return false;
        int code = event.getKeyCode();
        if (event.getAction() == KeyEvent.ACTION_UP) {
            if (code != heldKey) return false;
            heldKey = KeyEvent.KEYCODE_UNKNOWN;
            return true;
        }
        if (event.getAction() != KeyEvent.ACTION_DOWN) return false;
        if (event.getRepeatCount() > 0 && (code < KeyEvent.KEYCODE_DPAD_UP ||
                code > KeyEvent.KEYCODE_DPAD_RIGHT)) return code == heldKey;
        if (!handle(code)) return false;
        heldKey = code;
        return true;
    }

    boolean motion(MotionEvent event) {
        if (home == null || event.getAction() != MotionEvent.ACTION_MOVE ||
                !event.isFromSource(InputDevice.SOURCE_CLASS_JOYSTICK)) return false;
        // Android translates hat axes to D-pad key events. Consume the raw
        // joystick event here so a hat move doesn't advance two rows.
        float x = event.getAxisValue(MotionEvent.AXIS_HAT_X);
        float y = event.getAxisValue(MotionEvent.AXIS_HAT_Y);
        if (x == 0 && y == 0) { x = event.getX(); y = event.getY(); }
        if (Math.max(Math.abs(x), Math.abs(y)) < .55f) { axis = 0; return true; }
        int key = Math.abs(x) > Math.abs(y)
                ? (x > 0 ? KeyEvent.KEYCODE_DPAD_RIGHT : KeyEvent.KEYCODE_DPAD_LEFT)
                : (y > 0 ? KeyEvent.KEYCODE_DPAD_DOWN : KeyEvent.KEYCODE_DPAD_UP);
        long now = event.getEventTime();
        if (axis != key || now >= repeatAt) {
            repeatAt = now + (key == axis ? 150 : 390);
            axis = key;
            handle(key);
        }
        return true;
    }
}
