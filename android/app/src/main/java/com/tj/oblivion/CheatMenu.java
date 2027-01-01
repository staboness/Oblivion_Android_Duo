package com.tj.oblivion;

import android.content.Context;
import android.graphics.Typeface;
import android.graphics.drawable.ColorDrawable;
import android.text.Editable;
import android.text.InputFilter;
import android.text.InputType;
import android.text.TextWatcher;
import android.view.Gravity;
import android.view.KeyEvent;
import android.view.View;
import android.view.ViewGroup;
import android.view.inputmethod.InputMethodManager;
import android.webkit.WebView;
import android.widget.BaseAdapter;
import android.widget.Button;
import android.widget.EditText;
import android.widget.FrameLayout;
import android.widget.HorizontalScrollView;
import android.widget.LinearLayout;
import android.widget.ListView;
import android.widget.ScrollView;
import android.widget.TextView;

import java.io.File;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;
import java.util.Locale;
import java.util.TreeSet;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

/** A trusted sheet above the journal. OBUI can ask to open it, but cannot execute actions. */
final class CheatMenu {
    private static final int GOD = 1, HEALTH = 2, MAGICKA = 3, FATIGUE = 4,
            RECHARGE = 5, REPAIR = 6, NO_CLIP = 11;
    private static final int MATCH = ViewGroup.LayoutParams.MATCH_PARENT, WRAP = ViewGroup.LayoutParams.WRAP_CONTENT;
    private final Context context;
    private final WebView web;
    private final ObuiAppearance theme;
    private final File folder;
    private final GameText gameText;
    private final int ink, accent, muted, rule;
    private final UiWords words;
    private final ExecutorService worker = Executors.newSingleThreadExecutor();
    private LinearLayout sheet;
    private TextView message;
    private Button god, clipping;
    private CheatCatalog catalog;
    private String order, success;
    private boolean loading, browsing, items;
    private LinearLayout actionRow, actionBody;
    private int actionCount;
    private volatile int revision;

    CheatMenu(WebView web, ObuiAppearance theme, File folder, GameText gameText) {
        this.gameText = gameText;
        words = new UiWords(web.getContext(), gameText.language);
        this.web = web;
        this.theme = theme;
        this.folder = folder;
        context = web.getContext();
        ink = theme.color(context, R.color.launcher_ink);
        accent = theme.color(context, R.color.launcher_accent);
        muted = theme.color(context, R.color.launcher_muted);
        rule = (accent & 0xFFFFFF) | 0x55000000;
    }

    boolean visible() { return sheet != null; }

    void open() {
        if (visible() || !(web.getParent() instanceof FrameLayout)) return;
        sheet = new LinearLayout(context) {
            @Override public boolean dispatchKeyEvent(KeyEvent event) {
                int key = event.getKeyCode();
                if (key == KeyEvent.KEYCODE_BACK || key == KeyEvent.KEYCODE_ESCAPE || key == KeyEvent.KEYCODE_BUTTON_B) {
                    if (event.getAction() == KeyEvent.ACTION_UP) back();
                    return true;
                }
                return super.dispatchKeyEvent(event);
            }
        };
        sheet.setOrientation(LinearLayout.VERTICAL);
        sheet.setGravity(Gravity.CENTER_HORIZONTAL);
        sheet.setBackground(theme.backdrop(context));
        sheet.setClickable(true);
        sheet.setFocusableInTouchMode(true);
        sheet.setPadding(dp(13), dp(6), dp(13), dp(8));
        ((FrameLayout) web.getParent()).addView(sheet, new FrameLayout.LayoutParams(MATCH, MATCH));
        sheet.requestFocus();
        home();
        prepare();
    }

    void close() {
        if (!visible()) return;
        ++revision;
        hideKeyboard();
        if (sheet.getParent() instanceof ViewGroup) ((ViewGroup) sheet.getParent()).removeView(sheet);
        sheet = null;
        actionRow = actionBody = null;
        god = clipping = null;
        message = null;
        success = null;
    }

    void stop() {
        close();
        worker.shutdownNow();
        catalog = null;
    }

    private void hideKeyboard() {
        InputMethodManager input = context.getSystemService(InputMethodManager.class);
        if (input != null) input.hideSoftInputFromWindow(sheet.getWindowToken(), 0);
    }

    private void back() {
        if (browsing) home();
        else close();
    }

    private void prepare() {
        String files = new String(loadedFiles(), CheatCatalog.TEXT);
        if (files.isEmpty() || files.equals(order)) return;
        order = files;
        catalog = null;
        loading = true;
        worker.execute(() -> {
            CheatCatalog index = CheatCatalog.read(folder, files.split("\n", -1), gameText.charset);
            web.post(() -> {
                if (worker.isShutdown() || !files.equals(order)) return;
                catalog = index;
                loading = false;
                if (visible() && browsing) browse(items);
            });
        });
    }

    private void header(String title) {
        ++revision;
        hideKeyboard();
        sheet.removeAllViews();
        god = clipping = null;
        LinearLayout row = row();
        if (theme.stone()) {
            row.setBackground(theme.surface(context));
            row.setPadding(dp(9), dp(5), dp(9), dp(5));
        }
        row.addView(button("‹ Back", this::back), dp(90), dp(38));
        TextView heading = label(words.text(title), 22, accent);
        heading.setGravity(Gravity.CENTER);
        heading.setTypeface(theme.typeface(), Typeface.BOLD);
        row.addView(heading, flex());
        row.addView(new View(context), dp(90), 1);
        sheet.addView(row, MATCH, WRAP);
        sheet.addView(rule(), MATCH, 1);
        message = label("", 14, muted);
        message.setGravity(Gravity.CENTER);
        message.setMaxLines(2);
        sheet.addView(message, MATCH, WRAP);
    }

    private void home() {
        actionRow = actionBody = null;
        actionCount = 0;
        browsing = false;
        header("Arcane Tools");
        ScrollView scroll = new ScrollView(context);
        LinearLayout body = new LinearLayout(context);
        body.setOrientation(LinearLayout.VERTICAL);
        scroll.addView(body);
        sheet.addView(scroll, remaining());
        god = action(body, godLabel(), () -> run(GOD, 0, 0, null, "God Mode toggled"));
        clipping = action(body, clipLabel(), () -> run(NO_CLIP, 0, 0, null, "NoClip toggled"));
        action(body, "Restore Health", () -> run(HEALTH, 0, 0, null, "Health restored"));
        action(body, "Restore Magicka", () -> run(MAGICKA, 0, 0, null, "Magicka restored"));
        action(body, "Restore Fatigue", () -> run(FATIGUE, 0, 0, null, "Fatigue restored"));
        action(body, words.text("Teleport") + "    ›", () -> browse(false));
        action(body, words.text("Add Item") + "    ›", () -> browse(true));
        amounts(body, "Add Gold", 0xF);
        amounts(body, "Add Lockpicks", 0xA);
        action(body, "Recharge Weapon", () -> run(RECHARGE, 0, 0, null, "Weapon recharged"));
        action(body, "Repair Equipment", () -> run(REPAIR, 0, 0, null, "Equipped gear repaired"));
        message.setText(words.text("Changes affect your current game. Save first."));
    }

    private void amounts(LinearLayout body, String label, int id) {
        actionRow = null;
        LinearLayout row = row();
        TextView text = label(words.text(label), 17, ink);
        text.setPadding(dp(10), 0, 0, 0);
        row.addView(text, new LinearLayout.LayoutParams(0, WRAP, 2));
        for (int k : new int[]{1, 10, 100}) {
            Button button = button(k + "K", () -> run(CheatCatalog.ITEM, id, k * 1000, null,
                    "+" + k + "K " + words.text(id == 15 ? "gold" : "lockpicks")));
            row.addView(button, flex());
        }
        body.addView(row, MATCH, dp(45));
        body.addView(rule(), MATCH, 1);
    }

    private String godLabel() { return words.text("God Mode") + "     " + words.text(godMode() ? "On" : "Off"); }

    private String clipLabel() { return words.text("NoClip") + "     " + words.text(noClip() ? "On" : "Off"); }

    void poll() {
        if (!visible()) return;
        if (god != null && !godLabel().contentEquals(god.getText())) god.setText(godLabel());
        if (clipping != null && !clipLabel().contentEquals(clipping.getText())) clipping.setText(clipLabel());
        if (success == null) return;
        int code = status();
        if (code == 0) return;
        message.setText(words.text(code == 1 ? success : code == -2 ? "Already full or nothing to repair"
                : code == -3 ? "Equip an enchanted weapon first" : "Game rejected the action"));
        success = null;
    }

    private void run(int op, int id, int count, CheatCatalog.Entry entry, String result) {
        if (success != null) return;
        if (submit(op, id, count, entry == null ? null : entry.editor,
                entry == null ? 0 : entry.x, entry == null ? 0 : entry.y)) {
            message.setText(words.text("Working…"));
            success = result;
        } else message.setText(words.text("Action unavailable"));
    }

    private void browse(boolean inventory) {
        browsing = true;
        items = inventory;
        header(items ? "Add Item" : "Teleport");
        if (catalog == null) {
            message.setText(words.text(loading ? "Reading active plugins…" : "No active plugins found"));
            return;
        }
        List<CheatCatalog.Entry> source = items ? catalog.items : catalog.locations;
        LinearLayout inputs = row();
        EditText search = edit("Search name, plugin or Form ID", false);
        inputs.addView(search, flex());
        EditText amount = edit("Qty", true);
        if (items) {
            amount.setText("1");
            amount.setSelectAllOnFocus(true);
            inputs.addView(label("  " + words.text("Qty") + " ", 14, muted));
            inputs.addView(amount, dp(78), dp(40));
        }
        sheet.addView(inputs, MATCH, WRAP);
        HorizontalScrollView tabs = new HorizontalScrollView(context);
        LinearLayout categories = row();
        tabs.addView(categories);
        sheet.addView(tabs, MATCH, dp(42));
        ListView list = new ListView(context);
        list.setDivider(new ColorDrawable(rule));
        list.setDividerHeight(1);
        list.setCacheColorHint(0);
        sheet.addView(list, remaining());
        Results results = new Results();
        list.setAdapter(results);
        LinearLayout confirm = row();
        sheet.addView(confirm, MATCH, WRAP);
        list.setOnItemClickListener((parent, v, position, id) -> {
            CheatCatalog.Entry choice = results.getItem(position);
            hideKeyboard();
            confirm.removeAllViews();
            TextView title = label(choice.name, 16, accent);
            title.setMaxLines(2);
            confirm.addView(title, flex());
            confirm.addView(button(items ? "Add Item" : "Travel", () -> {
                int count = 1;
                if (items) {
                    try { count = Integer.parseInt(amount.getText().toString()); }
                    catch (NumberFormatException ignored) { count = 0; }
                    if (count < 1 || count > 100000) {
                        message.setText(words.text("Enter a quantity from 1 to 100,000"));
                        return;
                    }
                }
                run(choice.action, choice.id, count, choice, items ? words.text("Added") + " " + count + " × " + choice.name : "Travelling…");
            }), dp(102), dp(43));
        });

        TreeSet<String> groups = new TreeSet<>();
        for (CheatCatalog.Entry e : source) groups.add(e.category);
        List<String> choices = new ArrayList<>(groups);
        choices.add(0, "All");
        class Filter {
            String category = "All";
            void apply() {
                int token = ++revision;
                String selected = category;
                String query = search.getText().toString().trim().toLowerCase(Locale.ROOT);
                confirm.removeAllViews();
                results.show(Collections.emptyList());
                worker.execute(() -> {
                    List<CheatCatalog.Entry> found = new ArrayList<>();
                    for (CheatCatalog.Entry e : source) {
                        if (token != revision) return;
                        if ((selected.equals("All") || selected.equals(e.category)) && e.search.contains(query)) found.add(e);
                    }
                    web.post(() -> {
                        if (revision != token || !visible()) return;
                        results.show(found);
                        list.setSelection(0);
                        String warning = catalog.warnings.isEmpty() ? "" : " · " + words.text("Skipped") + " " + catalog.warnings.get(0);
                        message.setText(words.text(inventory ? "Items" : "Destinations") + "  " + found.size() + warning);
                    });
                });
            }
        }
        Filter filter = new Filter();
        for (String name : choices) {
            Button tab = button(name, () -> {
                filter.category = name;
                for (int i = 0; i < categories.getChildCount(); ++i)
                    theme.styleButton((Button) categories.getChildAt(i), i == choices.indexOf(name));
                filter.apply();
            });
            theme.styleButton(tab, name.equals("All"));
            categories.addView(tab, WRAP, dp(38));
        }
        search.addTextChangedListener(new TextWatcher() {
            @Override public void beforeTextChanged(CharSequence s, int start, int count, int after) {}
            @Override public void onTextChanged(CharSequence s, int start, int before, int count) { filter.apply(); }
            @Override public void afterTextChanged(Editable s) {}
        });
        filter.apply();
    }

    private final class Results extends BaseAdapter {
        List<CheatCatalog.Entry> entries = Collections.emptyList();
        void show(List<CheatCatalog.Entry> values) { entries = values; notifyDataSetChanged(); }
        @Override public int getCount() { return entries.size(); }
        @Override public CheatCatalog.Entry getItem(int position) { return entries.get(position); }
        @Override public long getItemId(int position) { return getItem(position).id; }
        @Override public View getView(int position, View recycled, ViewGroup parent) {
            LinearLayout row = (LinearLayout) recycled;
            if (row == null) {
                row = new LinearLayout(context);
                row.setOrientation(LinearLayout.VERTICAL);
                row.setPadding(dp(8), dp(5), dp(8), dp(5));
                row.addView(label("", 17, ink));
                row.addView(label("", 13, muted));
            }
            CheatCatalog.Entry e = getItem(position);
            ((TextView) row.getChildAt(0)).setText(e.name);
            ((TextView) row.getChildAt(1)).setText(words.text(e.category) + "  ·  " + e.plugin + "  ·  " + e.hex);
            return row;
        }
    }

    private EditText edit(String hint, boolean numeric) {
        EditText field = new EditText(context);
        field.setSingleLine(true);
        field.setInputType(numeric ? InputType.TYPE_CLASS_NUMBER : InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS);
        field.setFilters(new InputFilter[]{new InputFilter.LengthFilter(numeric ? 6 : 100)});
        field.setHint(words.text(hint));
        field.setHintTextColor(muted);
        field.setTextColor(ink);
        field.setTextSize(15);
        field.setBackground(theme.surface(context));
        field.setPadding(dp(8), 0, dp(6), 0);
        return field;
    }

    private Button action(LinearLayout body, String name, Runnable click) {
        Button b = button(name, click);
        b.setGravity(Gravity.START | Gravity.CENTER_VERTICAL);
        b.setTextSize(17);
        b.setBackground(theme.collection() ? theme.arcaneAction(context, false) : theme.ripple(context, null));
        b.setTextColor(ink);
        if (theme.collection()) {
            // Fixed-size line glyphs, independent of translated captions and
            // dynamic ON/OFF labels. Keep native callbacks and amount controls.
            b.setCompoundDrawablesWithIntrinsicBounds(new ArcaneGlyph(accent, actionCount++, dp(17)), null, null, null);
            b.setCompoundDrawablePadding(dp(7));
        }
        if (theme.arcaneGrid()) {
            if (actionBody != body || actionRow == null || actionRow.getChildCount() == 2) {
                actionBody = body;
                actionRow = row();
                body.addView(actionRow, MATCH, WRAP);
            }
            if (theme.stone()) {
                b.setGravity(Gravity.CENTER);
                b.setPadding(dp(16), 0, dp(16), 0);
            }
            LinearLayout.LayoutParams cell = new LinearLayout.LayoutParams(0, dp(theme.stone() ? 54 : 48), 1);
            cell.setMargins(dp(2), dp(2), dp(2), dp(2));
            actionRow.addView(b, cell);
        } else {
            body.addView(b, MATCH, dp(44));
            body.addView(rule(), MATCH, 1);
        }
        return b;
    }

    private Button button(String text, Runnable click) {
        Button button = new Button(context);
        button.setAllCaps(false);
        button.setTypeface(theme.typeface());
        button.setTextSize(15);
        button.setSingleLine(true);
        button.setAutoSizeTextTypeUniformWithConfiguration(11, 15, 1, android.util.TypedValue.COMPLEX_UNIT_SP);
        button.setText(words.text(text));
        button.setMinWidth(0);
        button.setMinimumWidth(0);
        theme.styleButton(button, false);
        button.setPadding(dp(10), 0, dp(10), 0);
        button.setOnClickListener(v -> click.run());
        return button;
    }

    private int dp(int n) { return Math.round(context.getResources().getDisplayMetrics().density * n); }
    private LinearLayout.LayoutParams flex() { return new LinearLayout.LayoutParams(0, dp(43), 1); }
    private LinearLayout.LayoutParams remaining() { return new LinearLayout.LayoutParams(MATCH, 0, 1); }
    private LinearLayout row() {
        LinearLayout row = new LinearLayout(context);
        row.setGravity(Gravity.CENTER_VERTICAL);
        return row;
    }
    private View rule() {
        View divider = new View(context);
        divider.setBackgroundColor(rule);
        return divider;
    }
    private TextView label(String name, int size, int color) {
        TextView label = new TextView(context);
        label.setText(name);
        label.setTextSize(size);
        label.setTypeface(theme.typeface());
        label.setTextColor(color);
        label.setGravity(Gravity.CENTER_VERTICAL);
        return label;
    }

    private static native byte[] loadedFiles();
    private static native boolean submit(int action, int id, int amount, String editor, int x, int y);
    private static native boolean godMode();
    private static native boolean noClip();
    private static native int status();
}
