package com.tj.oblivion;

import android.view.Gravity;
import android.view.View;
import android.widget.Button;
import android.widget.CheckBox;
import android.widget.LinearLayout;
import android.widget.TextView;
import java.io.File;
import java.io.IOException;
import java.util.ArrayList;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;
import java.util.Objects;

/** Load the Mods tab on demand. A stale folder scan cannot replace a newer draft. */
final class LauncherPlugins {
    private final LauncherActivity owner;
    private final Button toggle;
    private final LinearLayout body;
    private final ObuiAppearance appearance;
    private File game;
    private int revision;
    private Editor editor;
    private boolean saved;

    LauncherPlugins(LauncherActivity owner, LinearLayout body, Button toggle, ObuiAppearance appearance) {
        this.appearance = appearance;
        this.owner = owner;
        this.body = body;
        this.toggle = toggle;
    }

    void select(boolean active) {
        if (active && game != null && editor == null) {
            close();
            load();
        }
    }

    void update(String path, boolean ready, boolean busy) {
        File selected = ready ? new File(path) : null;
        if (!Objects.equals(selected, game)) {
            close();
            saved = false;
            game = selected;
            if (game != null && toggle.isSelected()) load();
        }
        toggle.setEnabled(ready && !busy);
        toggle.setAlpha(ready ? 1f : .45f);
        body.setEnabled(!busy);
        if (editor != null) editor.enable(!busy);
    }

    private void close() {
        ++revision;
        editor = null;
        body.removeAllViews();
    }

    private void load() {
        File folder = game;
        int request = ++revision;
        owner.text(body, owner.getText(R.string.launcher_plugins_loading), 14, R.color.launcher_muted);
        new Thread(() -> {
            try {
                PluginSelection selection = new PluginSelection(folder);
                owner.runOnUiThread(() -> loaded(request, selection, null));
            } catch (IOException | SecurityException e) {
                owner.runOnUiThread(() -> loaded(request, null, e.getMessage()));
            }
        }, "duo-plugin-scan").start();
    }

    private void loaded(int request, PluginSelection selection, String error) {
        if (request != revision || !body.isAttachedToWindow()) return;
        body.removeAllViews();
        if (selection == null) {
            owner.text(body, error, 14, R.color.launcher_error);
            return;
        }
        editor = new Editor(selection);
        if (saved) {
            editor.status.setText(R.string.launcher_plugins_saved);
            saved = false;
        }
        editor.enable(body.isEnabled());
    }

    private final class Editor {
        final PluginSelection selection;
        final PluginDraft draft;
        final Map<String, LinearLayout> items = new LinkedHashMap<>();
        final LinearLayout rows = new LinearLayout(body.getContext());
        final TextView status;
        final Button apply, discard;

        Editor(PluginSelection selection) {
            this.selection = selection;
            draft = new PluginDraft(selection);
            owner.text(body, owner.getText(R.string.launcher_plugins_help), 14, R.color.launcher_muted);
            status = owner.text(body, "", 14, R.color.launcher_accent);
            apply = owner.folderButton(body, R.string.launcher_plugins_apply, v -> save());
            discard = owner.folderButton(body, R.string.launcher_plugins_discard, v -> {
                close();
                load();
            });
            rows.setOrientation(LinearLayout.VERTICAL);
            body.addView(rows);
            for (PluginSelection.Entry item : selection.entries.values()) {
                String name = item.name;
                String label = name;
                if (item.error != null) label += "\n" + item.error;
                else if (!item.masters.isEmpty()) label += "\n" + owner.getString(
                        R.string.launcher_plugins_requires, String.join(", ", item.masters));
                LinearLayout row = new LinearLayout(body.getContext());
                row.setGravity(Gravity.CENTER_VERTICAL);
                android.graphics.drawable.StateListDrawable background = new android.graphics.drawable.StateListDrawable();
                background.addState(new int[]{android.R.attr.state_activated}, appearance.surface(row.getContext()));
                row.setBackground(background);
                CheckBox box = owner.checkbox(row, label);
                box.setLayoutParams(new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1));
                box.setOnClickListener(v -> {
                    draft.enable(name, box.isChecked());
                    arrange(row);
                });
                PluginHandle handle = new PluginHandle(rows, row, name, to -> {
                    if (!body.isEnabled() || editor != this) return;
                    if (draft.move(name, to)) arrange(row);
                    else {
                        status.setText(R.string.launcher_plugins_locked);
                        row.announceForAccessibility(status.getText());
                    }
                });
                handle.setTextColor(toggle.getTextColors());
                items.put(name, row);
            }
            arrange(null);
        }

        void enable(boolean enabled) {
            apply.setEnabled(enabled && draft.changed());
            discard.setEnabled(enabled && draft.changed());
            discard.setVisibility(draft.changed() ? View.VISIBLE : View.GONE);
            for (String name : items.keySet()) {
                LinearLayout row = items.get(name);
                boolean active = draft.order.contains(name);
                boolean base = name.equalsIgnoreCase(PluginSelection.BASE);
                CheckBox box = (CheckBox) row.getChildAt(0);
                box.setChecked(active);
                box.setEnabled(enabled && !base && (active || selection.entries.get(name).error == null));
                View handle = row.getChildAt(1);
                handle.setVisibility(active && !base ? View.VISIBLE : View.GONE);
                handle.setEnabled(enabled);
            }
        }

        void arrange(LinearLayout moved) {
            rows.removeAllViews();
            for (String name : draft.order) rows.addView(items.get(name));
            for (LinearLayout row : items.values()) if (row.getParent() == null) rows.addView(row);
            enable(body.isEnabled());
            status.setText(draft.changed() ? owner.getText(R.string.launcher_plugins_pending) : "");
            if (moved != null) moved.post(() -> moved.requestRectangleOnScreen(
                    new android.graphics.Rect(0, 0, moved.getWidth(), moved.getHeight())));
        }

        void save() {
            if (editor != this || !body.isEnabled() || !owner.beginPluginWrite()) return;
            List<String> next = new ArrayList<>(draft.order);
            status.setText(R.string.launcher_plugins_writing);
            new Thread(() -> {
                String error = null;
                try {
                    selection.save(next);
                } catch (IOException | SecurityException e) {
                    error = owner.getString(R.string.launcher_plugins_error, e.getMessage());
                }
                String failure = error;
                owner.runOnUiThread(() -> {
                    owner.endPluginWrite();
                    if (editor != this || !body.isAttachedToWindow()) return;
                    if (failure != null) {
                        status.setText(failure);
                        return;
                    }
                    close();
                    saved = true;
                    load();
                });
            }, "duo-plugin-save").start();
        }
    }
}
