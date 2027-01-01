package com.tj.oblivion;

import android.app.AlertDialog;
import android.content.Intent;
import android.content.SharedPreferences;
import android.net.Uri;
import android.os.Build;
import android.view.View;
import android.widget.AdapterView;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.Spinner;
import android.widget.TextView;
import android.widget.Toast;
import java.io.IOException;
import java.io.InputStream;
import java.util.ArrayList;
import java.util.List;

/** Display tab. Import stores a copy, only explicit selection enables native code. */
final class DriverPanel {
    static final int PICK = 5;
    private final LauncherActivity owner;
    private final Spinner driver;
    private final TextView status;
    private final Button add, remove;
    private final SharedPreferences prefs;
    private DriverArchive selected;
    private boolean importing;

    DriverPanel(LauncherActivity activity, LinearLayout display) {
        owner = activity;
        prefs = DriverRuntime.config(owner);
        owner.text(display, owner.getText(R.string.driver_title), 18, R.color.launcher_accent);
        driver = owner.spinnerField(display, owner.getString(R.string.driver_pick), new String[]{});
        driver.getLayoutParams().width = LauncherActivity.dp(display.getContext(), 210);
        status = owner.text(display, "", 14, R.color.launcher_muted);
        LinearLayout row = new LinearLayout(display.getContext());
        display.addView(row);
        add = owner.folderButton(row, R.string.driver_import, v -> {
            owner.saveChoices();
            Intent open = new Intent(Intent.ACTION_OPEN_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE)
                    .setType("*/*").putExtra(Intent.EXTRA_MIME_TYPES,
                            new String[]{"application/zip", "application/x-zip-compressed", "application/octet-stream"});
            try { owner.startActivityForResult(open, PICK); }
            catch (android.content.ActivityNotFoundException e) { message(R.string.driver_error); }
        });
        remove = owner.folderButton(row, R.string.driver_remove, v -> confirmRemove());
        owner.text(display, owner.getText(R.string.driver_trust), 13, R.color.launcher_muted);
        refresh();
    }

    private void refresh() {
        List<DriverArchive> packs = DriverArchive.list(DriverRuntime.root(owner), Build.VERSION.SDK_INT);
        List<String> names = new ArrayList<>();
        names.add(owner.getString(R.string.driver_system));
        String active = prefs.getString(DriverRuntime.SELECTED, "");
        int index = 0;
        for (DriverArchive pack : packs) {
            names.add(pack.name + (pack.version.isEmpty() || pack.name.contains(pack.version) ? "" : " · " + pack.version));
            if (pack.id.equals(active)) index = names.size() - 1;
        }
        driver.setOnItemSelectedListener(null);
        owner.setSpinnerItems(driver, names.toArray(new String[0]));
        driver.setSelection(index);
        selected = index == 0 ? null : packs.get(index - 1);
        update();
        driver.setOnItemSelectedListener(new AdapterView.OnItemSelectedListener() {
            @Override public void onNothingSelected(AdapterView<?> parent) {}
            @Override public void onItemSelected(AdapterView<?> parent, View view, int pos, long id) {
                if (pos < 0 || pos > packs.size() || pos != driver.getSelectedItemPosition()) return;
                DriverArchive next = pos == 0 ? null : packs.get(pos - 1);
                if (selected == next) return;
                selected = next;
                DriverRuntime.select(owner, next == null ? "" : next.id);
                update();
            }
        });
    }

    private void update() {
        add.setEnabled(!importing);
        driver.setEnabled(!importing);
        remove.setEnabled(!importing);
        remove.setVisibility(selected == null ? View.GONE : View.VISIBLE);
        if (importing) status.setText(R.string.driver_importing);
        else if (prefs.contains(DriverRuntime.PENDING)) status.setText(R.string.driver_failed);
        else if (selected == null) status.setText(R.string.driver_system_info);
        else {
            String gpu = prefs.getString(DriverRuntime.DEVICE, null);
            status.setText(String.join(" · ", selected.name, selected.id.substring(0, 8),
                    gpu == null ? owner.getString(R.string.driver_next) : gpu));
        }
    }

    private void message(int id) { Toast.makeText(owner, id, Toast.LENGTH_LONG).show(); }

    private void confirmRemove() {
        DriverArchive item = selected;
        if (item == null) return;
        new AlertDialog.Builder(owner).setMessage(owner.getString(R.string.driver_confirm, item.name))
                .setNegativeButton(android.R.string.cancel, null)
                .setPositiveButton(R.string.driver_remove, (dialog, which) -> {
                    DriverRuntime.select(owner, "");
                    try { item.delete(); }
                    catch (IOException e) { message(R.string.driver_error); }
                    refresh();
                }).show();
    }

    void importFrom(Uri uri) {
        if (importing || !"content".equals(uri.getScheme())) return;
        importing = true;
        update();
        new Thread(() -> {
            int result = R.string.driver_added;
            try (InputStream input = owner.getContentResolver().openInputStream(uri)) {
                if (input == null) throw new IOException("Missing document");
                DriverArchive.install(DriverRuntime.root(owner), input, Build.VERSION.SDK_INT);
            } catch (IOException | RuntimeException e) {
                result = R.string.driver_error;
            }
            int label = result;
            owner.runOnUiThread(() -> {
                if (owner.isDestroyed() || owner.isFinishing()) return;
                importing = false;
                owner.refreshDrivers();
                message(label);
            });
        }, "DuoDriverImport").start();
    }

    void reload() { if (!importing) refresh(); }
}
