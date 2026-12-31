package com.tj.oblivion;

import android.view.View;
import android.widget.Button;
import android.widget.CheckBox;
import android.widget.LinearLayout;
import android.widget.TextView;
import java.io.File;
import java.io.IOException;
import java.util.ArrayList;
import java.util.List;
import java.util.Set;

/** Lazy editor inside Game files. Reading the list never activates anything. */
final class LauncherPlugins {
    private final LauncherActivity owner;
    private final Button toggle;
    private final LinearLayout body;
    private File game;
    private boolean loading;

    LauncherPlugins(LauncherActivity owner, LinearLayout group) {
        this.owner = owner;
        toggle = owner.folderButton(group, R.string.launcher_plugins, v -> {
            if (loading || game == null) return;
            if (bodyVisible()) clear();
            else load();
        });
        body = new LinearLayout(group.getContext());
        body.setOrientation(LinearLayout.VERTICAL);
        group.addView(body);
    }

    void update(String path, boolean ready, boolean busy) {
        File selected = ready ? new File(path) : null;
        if (!java.util.Objects.equals(selected, game)) {
            clear();
            game = selected;
        }
        toggle.setVisibility(ready ? View.VISIBLE : View.GONE);
        toggle.setEnabled(!busy && !loading);
        body.setEnabled(!busy);
    }

    private boolean bodyVisible() { return body.getChildCount() != 0; }

    private void clear() {
        toggle.setText(R.string.launcher_plugins);
        body.removeAllViews();
    }

    private void load() {
        File folder = game;
        loading = true;
        toggle.setEnabled(false);
        toggle.setText(R.string.launcher_plugins_loading);
        new Thread(() -> {
            try {
                PluginSelection selection = new PluginSelection(folder);
                owner.runOnUiThread(() -> loaded(folder, selection, null));
            } catch (IOException | SecurityException e) {
                owner.runOnUiThread(() -> loaded(folder, null, e.getMessage()));
            }
        }, "duo-plugin-scan").start();
    }

    private void loaded(File folder, PluginSelection selection, String error) {
        loading = false;
        if (!toggle.isAttachedToWindow()) return;
        toggle.setEnabled(true);
        if (!folder.equals(game)) { clear(); return; }
        toggle.setText(R.string.launcher_plugins_hide);
        if (selection == null) {
            owner.text(body, error, 14, R.color.launcher_error);
            return;
        }
        owner.text(body, owner.getText(R.string.launcher_plugins_help), 14, R.color.launcher_muted);
        Set<String> enabled = PluginSelection.names();
        enabled.addAll(selection.initial);
        List<CheckBox> boxes = new ArrayList<>();
        for (PluginSelection.Entry item : selection.entries.values()) {
            String label = item.name;
            if (item.error != null) label += "\n" + item.error;
            else if (!item.masters.isEmpty()) label += "\n" + owner.getString(
                    R.string.launcher_plugins_requires, String.join(", ", item.masters));
            CheckBox box = owner.checkbox(body, label);
            box.setChecked(enabled.contains(item.name));
            box.setEnabled(!item.name.equalsIgnoreCase(PluginSelection.BASE) && (item.error == null || box.isChecked()));
            boxes.add(box);
        }
        TextView status = owner.text(body, "", 14, R.color.launcher_accent);
        Button apply = owner.folderButton(body, R.string.launcher_plugins_apply, v -> {});
        apply.setEnabled(false);
        int index = 0;
        for (String name : selection.entries.keySet()) {
            boxes.get(index++).setOnCheckedChangeListener((box, checked) -> {
                if (checked) enabled.add(name); else enabled.remove(name);
                apply.setEnabled(!enabled.equals(selection.initial));
                status.setText(enabled.equals(selection.initial) ? "" : owner.getText(R.string.launcher_plugins_pending));
            });
        }
        apply.setOnClickListener(v -> {
            if (!body.isEnabled() || !folder.equals(game) || !owner.beginPluginWrite()) return;
            Set<String> draft = PluginSelection.names();
            draft.addAll(enabled);
            apply.setEnabled(false);
            status.setText(R.string.launcher_plugins_writing);
            new Thread(() -> {
                String failure = null;
                try {
                    selection.save(draft);
                } catch (IOException | SecurityException e) {
                    failure = owner.getString(R.string.launcher_plugins_error, e.getMessage());
                }
                String message = failure;
                owner.runOnUiThread(() -> {
                    owner.endPluginWrite();
                    if (!apply.isAttachedToWindow()) return;
                    if (message == null) {
                        clear();
                        owner.text(body, owner.getText(R.string.launcher_plugins_saved), 14, R.color.launcher_success);
                        toggle.setText(R.string.launcher_plugins_hide);
                    } else {
                        status.setText(message);
                        apply.setEnabled(!enabled.equals(selection.initial));
                    }
                });
            }, "duo-plugin-save").start();
        });
    }
}
