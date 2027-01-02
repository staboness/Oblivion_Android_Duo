package com.tj.oblivion;

import android.Manifest;
import android.app.Activity;
import android.app.ActivityManager;
import android.app.ActivityOptions;
import android.app.AlertDialog;
import android.app.Presentation;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.pm.PackageManager;
import android.content.res.ColorStateList;
import android.graphics.Point;
import android.graphics.Typeface;
import android.graphics.drawable.StateListDrawable;
import android.hardware.display.DisplayManager;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Environment;
import android.os.Handler;
import android.os.Looper;
import android.provider.DocumentsContract;
import android.provider.Settings;
import android.text.TextUtils;
import android.util.Log;
import android.util.TypedValue;
import android.view.Display;
import android.view.Gravity;
import android.view.KeyEvent;
import android.view.LayoutInflater;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewGroup;
import android.widget.AdapterView;
import android.widget.ArrayAdapter;
import android.widget.Button;
import android.widget.CheckBox;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.Spinner;
import android.widget.TextView;
import java.io.File;
import java.io.IOException;
import java.util.ArrayList;
import java.util.Collections;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;

/* Start screen, in the spirit of the PC OblivionLauncher: pick the folder that
 * holds the Oblivion install, set the graphics options, press Play. The options
 * are written to Oblivion.ini (where the game reads them) before the game
 * starts; the folder is passed to the native side as argv[1]. */
public class LauncherActivity extends Activity {
    private static final int REQ_FOLDER = 1, REQ_PERM = 2, REQ_SAVES_FOLDER = 3, REQ_THEME_FOLDER = 4;
    private static final String STATE_PENDING_PICKER = "pending_picker";
    private static final String STATE_SETTINGS_ON_PRIMARY = "settings_on_primary";
    private static final String EXTRA_PRIMARY_DISPLAY_REQUESTED = "primary_display_requested";
    private SharedPreferences prefs;
    private String uiLanguage;
    private UiWords words;
    private boolean changingLanguage;
    private static final String STATE_TAB = "launcher_tab";

    @Override protected void attachBaseContext(Context base) {
        uiLanguage = UiWords.launcherLanguage(base.getSharedPreferences("launcher", MODE_PRIVATE));
        super.attachBaseContext(UiWords.localized(base, uiLanguage));
    }

    private TextView folderText, folderStatus, homeStatus, savesFolderText, secondScreenStatus;
    private Button playButton;
    private Button resetSavesFolder;
    private int pendingPicker;
    private boolean pendingPlay;
    private boolean askedAllFiles;
    private boolean preparingSaves;
    private LauncherPlugins plugins;
    private DriverPanel drivers;

    void refreshDrivers() { if (drivers != null) drivers.reload(); }
    private LauncherTabs tabs;
    private int settingsTab = R.string.launcher_game_files;
    private boolean writingPlugins;
    private final Map<String, Spinner> spinners = new LinkedHashMap<>();
    private final Map<String, CheckBox> checks = new LinkedHashMap<>();
    private List<ObuiPack> obuiPacks = Collections.emptyList();
    private ObuiAppearance appearance = new ObuiAppearance(Collections.emptyMap());
    private String appliedTheme;
    private boolean themesStarted;
    private Spinner themeSpinner;
    private LinearLayout launcherRoot;
    private LinearLayout homePage;
    private FrameLayout settingsHost;
    private View settingsPanel;
    private TextView homeTitle, credits, version;
    private CheckBox secondScreenToggle;
    private Spinner journalMode;
    private CheckBox disableNativeJournal;
    private TextView journalHelp;
    private Button primaryPlayButton, settingsDisplayButton;
    private boolean settingsOnPrimary;
    private DisplayManager displayManager;
    private final LauncherDisplay settingsDisplay = new LauncherDisplay();
    private final DisplayManager.DisplayListener displayListener = new DisplayManager.DisplayListener() {
        @Override public void onDisplayAdded(int id) { updateSettingsDisplay(); }
        @Override public void onDisplayRemoved(int id) { updateSettingsDisplay(); }
        @Override public void onDisplayChanged(int id) { updateSettingsDisplay(); }
    };

    /* option key -> labels, and the INI values each label stands for */
    private int[] screen() {
        Point sz = new Point();
        getWindowManager().getDefaultDisplay().getRealSize(sz);
        return new int[]{Math.max(sz.x, sz.y), Math.min(sz.x, sz.y)};
    }

    private int[][] modes(int aspect) {
        return LauncherSettings.modes(screen(), aspect);
    }

    @Override
    protected void onCreate(Bundle b) {
        super.onCreate(b);
        prefs = getSharedPreferences("launcher", MODE_PRIVATE);
        words = new UiWords(this, uiLanguage);
        if (b != null) settingsTab = b.getInt(STATE_TAB, R.string.launcher_game_files);
        displayManager = getSystemService(DisplayManager.class);
        settingsOnPrimary = b != null && b.getBoolean(STATE_SETTINGS_ON_PRIMARY);
        if (b != null) pendingPicker = b.getInt(STATE_PENDING_PICKER);
        try {
            obuiPacks = ObuiLibrary.scan(getAssets(), prefs.getString(ObuiFolders.EXTRA_FOLDER, null));
            ObuiPack initial = ObuiLibrary.load(obuiPacks, prefs.getString(OblivionActivity.EXTRA_HUD_THEME, null));
            appearance = initial.appearance;
            appliedTheme = initial.id;
        } catch (IOException e) {
            Log.w("OblivionLauncher", "Could not open the bundled OBUI archive", e);
        }
        buildUi();
        ensurePrimaryDisplay();
    }

    private void ensurePrimaryDisplay() {
        if (getWindowManager().getDefaultDisplay().getDisplayId() == Display.DEFAULT_DISPLAY
                || getIntent().getBooleanExtra(EXTRA_PRIMARY_DISPLAY_REQUESTED, false)) return;
        Intent launch = new Intent(this, LauncherActivity.class);
        launch.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_MULTIPLE_TASK);
        launch.putExtra(EXTRA_PRIMARY_DISPLAY_REQUESTED, true);
        ActivityOptions options = ActivityOptions.makeBasic().setLaunchDisplayId(Display.DEFAULT_DISPLAY);
        try {
            startActivity(launch, options.toBundle());
            finish();
        } catch (IllegalArgumentException | SecurityException e) {
            Log.w("OblivionLauncher", "Could not open the launcher on the primary display", e);
        }
    }

    @Override
    protected void onSaveInstanceState(Bundle outState) {
        outState.putInt(STATE_TAB, settingsTab);
        outState.putBoolean(STATE_SETTINGS_ON_PRIMARY, settingsOnPrimary);
        outState.putInt(STATE_PENDING_PICKER, pendingPicker);
        saveChoices();
        super.onSaveInstanceState(outState);
    }

    @Override
    protected void onStart() {
        super.onStart();
        if (displayManager != null) {
            displayManager.registerDisplayListener(displayListener, new Handler(Looper.getMainLooper()));
            updateSettingsDisplay();
        }
    }

    @Override
    protected void onResume() {
        super.onResume();
        if (themesStarted) refreshThemes();
        themesStarted = true;
        refreshFolder();
    }

    @Override
    protected void onStop() {
        settingsDisplay.navigation.clear();
        if (displayManager != null) displayManager.unregisterDisplayListener(displayListener);
        if (settingsDisplay.active()) showSettingsOnPrimary();
        else saveChoices();
        super.onStop();
    }

    @Override
    public void onBackPressed() {
        if (settingsOnPrimary) openPrimarySettings(false);
        else super.onBackPressed();
    }

    @Override public boolean dispatchKeyEvent(KeyEvent event) {
        return settingsDisplay.navigation.key(event) || super.dispatchKeyEvent(event);
    }

    @Override public boolean dispatchGenericMotionEvent(MotionEvent event) {
        return settingsDisplay.navigation.motion(event) || super.dispatchGenericMotionEvent(event);
    }

    @Override public boolean dispatchTouchEvent(MotionEvent event) {
        if (event.getAction() == MotionEvent.ACTION_DOWN) settingsDisplay.navigation.clear();
        return super.dispatchTouchEvent(event);
    }

    static int dp(Context context, int value) {
        return Math.round(TypedValue.applyDimension(
                TypedValue.COMPLEX_UNIT_DIP, value, context.getResources().getDisplayMetrics()));
    }

    TextView text(LinearLayout parent, CharSequence value, int size, int color) {
        TextView label = new TextView(parent.getContext());
        label.setText(value);
        label.setTextSize(size);
        label.setTypeface(Typeface.SERIF);
        label.setTextColor(appearance.color(parent.getContext(), color));
        parent.addView(label);
        return label;
    }

    void setSpinnerItems(Spinner spinner, String[] items) {
        ArrayAdapter<String> adapter = new ArrayAdapter<String>(
                spinner.getContext(), R.layout.launcher_choice, items) {
            @Override
            public View getView(int position, View recycled, ViewGroup parent) {
                TextView row = colorChoice(super.getView(position, recycled, parent));
                if (parent instanceof android.widget.ListView && row.getForeground() == null) {
                    StateListDrawable ring = new StateListDrawable();
                    ring.addState(new int[]{android.R.attr.state_activated}, appearance.focusRing(getContext()));
                    row.setForeground(ring);
                }
                return row;
            }

            @Override
            public View getDropDownView(int position, View recycled, ViewGroup parent) {
                TextView item = colorChoice(super.getDropDownView(position, recycled, parent));
                item.setSingleLine(false);
                item.setMaxLines(3);
                return item;
            }

            private TextView colorChoice(View view) {
                TextView label = (TextView) view;
                label.setTextColor(appearance.color(getContext(), R.color.launcher_ink));
                return label;
            }
        };
        adapter.setDropDownViewResource(R.layout.launcher_choice);
        spinner.setAdapter(adapter);
    }

    private Spinner spinner(LinearLayout parent, String key, String label, String[] items, int def) {
        Spinner spinner = spinnerField(parent, label, items);
        spinner.setSelection(Math.max(0, Math.min(prefs.getInt(key, def), items.length - 1)));
        spinners.put(key, spinner);
        return spinner;
    }

    Spinner spinnerField(LinearLayout parent, String label, String[] items) {
        Context context = parent.getContext();
        LinearLayout row = new LinearLayout(context);
        row.setOrientation(LinearLayout.HORIZONTAL);
        row.setGravity(Gravity.CENTER_VERTICAL);
        TextView title = text(row, label, 15, R.color.launcher_ink);
        title.setLayoutParams(new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1));
        Spinner spinner = new Spinner(context, Spinner.MODE_DROPDOWN);
        spinner.setId(View.generateViewId());
        title.setLabelFor(spinner.getId());
        spinner.setBackground(appearance.spinner(context));
        spinner.setPaddingRelative(dp(context, 4), 0, dp(context, 28), 0);
        spinner.setPopupBackgroundDrawable(appearance.surface(context));
        setSpinnerItems(spinner, items);
        LinearLayout.LayoutParams fieldSize = new LinearLayout.LayoutParams(dp(context, 136), dp(context, 48));
        fieldSize.topMargin = dp(context, 2);
        fieldSize.bottomMargin = dp(context, 2);
        row.addView(spinner, fieldSize);
        parent.addView(row);
        return spinner;
    }

    Button folderButton(LinearLayout parent, int label, View.OnClickListener action) {
        Context context = parent.getContext();
        Button button = new Button(context);
        button.setText(label);
        button.setAllCaps(false);
        button.setTypeface(Typeface.SERIF);
        appearance.styleButton(button, false);
        button.setPaddingRelative(dp(context, 16), 0, dp(context, 16), 0);
        button.setStateListAnimator(null);
        button.setMinHeight(dp(context, 48));
        button.setOnClickListener(action);
        LinearLayout.LayoutParams size = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        size.topMargin = dp(context, 6);
        parent.addView(button, size);
        return button;
    }

    private CheckBox check(LinearLayout parent, String key, String label, boolean def) {
        CheckBox checkbox = checkbox(parent, label);
        checkbox.setChecked(prefs.getBoolean(key, def));
        checks.put(key, checkbox);
        return checkbox;
    }

    CheckBox checkbox(LinearLayout parent, String label) {
        Context context = parent.getContext();
        CheckBox checkbox = new CheckBox(context);
        checkbox.setText(label);
        checkbox.setTextSize(15);
        checkbox.setTypeface(Typeface.SERIF);
        checkbox.setTextColor(appearance.color(context, R.color.launcher_ink));
        checkbox.setButtonTintList(new ColorStateList(
                new int[][]{new int[]{android.R.attr.state_checked}, new int[0]},
                new int[]{appearance.color(context, R.color.launcher_accent),
                        appearance.color(context, R.color.launcher_muted)}));
        checkbox.setBackground(appearance.ripple(context, null));
        checkbox.setMinHeight(dp(context, 48));
        parent.addView(checkbox);
        return checkbox;
    }

    private void buildUi() {
        launcherRoot = new LinearLayout(this);
        launcherRoot.setOrientation(LinearLayout.VERTICAL);
        launcherRoot.setClipToOutline(true);
        homePage = new LinearLayout(this);
        homePage.setOrientation(LinearLayout.VERTICAL);
        launcherRoot.addView(homePage, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, 0, 1));
        View header = getLayoutInflater().inflate(R.layout.launcher_header, homePage, false);
        homeTitle = header.findViewById(R.id.launcher_title);
        credits = header.findViewById(R.id.launcher_credits);
        credits.setOnClickListener(v -> showCredits());
        homePage.addView(header, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, 0, 1));
        homeStatus = text(homePage, "", 14, R.color.launcher_muted);
        homeStatus.setGravity(Gravity.CENTER);
        homeStatus.setPaddingRelative(dp(this, 14), 0, dp(this, 14), dp(this, 6));
        View primaryActions = getLayoutInflater().inflate(R.layout.launcher_primary_actions, homePage, false);
        primaryPlayButton = primaryActions.findViewById(R.id.launcher_primary_play);
        primaryPlayButton.setOnClickListener(v -> {
            if (playButton.isEnabled()) play();
            else chooseFolder(REQ_FOLDER);
        });
        settingsDisplayButton = primaryActions.findViewById(R.id.launcher_settings_display);
        settingsDisplayButton.setOnClickListener(v -> openPrimarySettings(true));
        homePage.addView(primaryActions);
        settingsHost = new FrameLayout(this);
        launcherRoot.addView(settingsHost, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, 0, 1));
        version = text(launcherRoot, getString(R.string.launcher_version, BuildConfig.VERSION_NAME),
                12, R.color.launcher_muted);
        version.setPaddingRelative(dp(this, 14), 0, dp(this, 14), dp(this, 6));
        styleHome();
        showSettingsOnPrimary();
        setContentView(launcherRoot);
    }

    private void styleHome() {
        launcherRoot.setBackground(appearance.backdrop(this));
        homeTitle.setTextColor(appearance.color(this, R.color.launcher_ink));
        credits.setTextColor(appearance.color(this, R.color.launcher_muted));
        credits.setBackground(appearance.ripple(this, null));
        version.setTextColor(appearance.color(this, R.color.launcher_muted));
        appearance.styleButton(settingsDisplayButton, false);
    }

    private void showCredits() {
        LinearLayout content = new LinearLayout(this);
        content.setOrientation(LinearLayout.VERTICAL);
        content.setPadding(dp(this, 24), dp(this, 20), dp(this, 24), dp(this, 8));
        text(content, getText(R.string.launcher_credits), 22, R.color.launcher_accent);
        TextView details = text(content, getText(R.string.launcher_credit_details), 16, R.color.launcher_ink);
        details.setPadding(0, dp(this, 12), 0, 0);
        AlertDialog dialog = new AlertDialog.Builder(this)
                .setView(content)
                .setPositiveButton(android.R.string.ok, null)
                .show();
        dialog.getWindow().setBackgroundDrawable(appearance.surface(this));
        dialog.getButton(AlertDialog.BUTTON_POSITIVE).setTextColor(appearance.color(this, R.color.launcher_accent));
    }

    private void useTheme(ObuiPack pack) {
        if (pack.id.equals(appliedTheme)) return;
        // Selection changes arrive during Spinner layout. Rebuild after that layout completes.
        Spinner source = themeSpinner;
        source.post(() -> {
            if (source != themeSpinner || isDestroyed() || isFinishing()
                    || source.getSelectedItemPosition() != obuiPacks.indexOf(pack)) return;
            saveChoices();
            applyTheme(ObuiLibrary.load(obuiPacks, pack.id), true);
        });
    }

    private void refreshThemes() {
        try {
            saveChoices();
            obuiPacks = ObuiLibrary.scan(getAssets(), prefs.getString(ObuiFolders.EXTRA_FOLDER, null));
            applyTheme(ObuiLibrary.load(obuiPacks, prefs.getString(OblivionActivity.EXTRA_HUD_THEME, null)), false);
        } catch (IOException e) {
            Log.w("OblivionLauncher", "Could not refresh themes", e);
        }
    }

    private void applyTheme(ObuiPack pack, boolean selected) {
        // A temporary fallback (e.g. SD card disconnected) is not a user choice.
        if (selected) prefs.edit().putString(OblivionActivity.EXTRA_HUD_THEME, pack.id).apply();
        appearance = pack.appearance;
        appliedTheme = pack.id;
        View scroll = settingsPanel.findViewById(R.id.launcher_settings_scroll);
        int position = scroll.getScrollY();
        styleHome();
        if (!settingsDisplay.active()) {
            showSettingsOnPrimary();
        } else {
            settingsDisplay.replaceContent(this::buildSecondarySettings);
            refreshFolder();
            updateSettingsUi();
        }
        View next = settingsPanel.findViewById(R.id.launcher_settings_scroll);
        next.post(() -> next.scrollTo(0, position));
    }

    private Display secondaryDisplay() {
        return SecondaryDisplay.find(displayManager, getWindowManager().getDefaultDisplay().getDisplayId());
    }

    private void openPrimarySettings(boolean open) {
        settingsOnPrimary = open;
        updateSettingsDisplay();
    }

    private void updateSettingsUi() {
        boolean onPrimary = settingsOnPrimary && !settingsDisplay.active();
        homePage.setVisibility(onPrimary ? View.GONE : View.VISIBLE);
        settingsHost.setVisibility(onPrimary ? View.VISIBLE : View.GONE);
        settingsDisplayButton.setVisibility(!settingsDisplay.active() ? View.VISIBLE : View.GONE);
        boolean available = secondaryDisplay() != null;
        boolean dual = prefs.getBoolean(OblivionActivity.EXTRA_DUAL_SCREEN, available);
        secondScreenToggle.setChecked(dual);
        // Tabs own page visibility. Only the journal controls require a second screen.
        updateJournalOptions(dual);
        secondScreenStatus.setText(!dual ? R.string.launcher_display_single
                : available ? R.string.launcher_display_detected : R.string.launcher_display_missing);
        settingsDisplay.navigation.bind(homePage, settingsPanel, primaryPlayButton, appearance);
    }

    private void updateJournalOptions(boolean dual) {
        DuoJournalMode mode = DuoJournalMode.fromId(journalMode.getSelectedItemPosition());
        boolean nativeOptionEnabled = dual && mode.allowsDisableNative();
        journalMode.setEnabled(dual);
        disableNativeJournal.setEnabled(nativeOptionEnabled);
        disableNativeJournal.setAlpha(nativeOptionEnabled ? 1f : .45f);
        journalHelp.setText(mode == DuoJournalMode.PAUSED
                ? R.string.launcher_journal_paused_help : R.string.launcher_journal_live_help);
    }

    private void updateSettingsDisplay() {
        if (isFinishing() || isDestroyed()) return;
        Display secondary = prefs.getBoolean(OblivionActivity.EXTRA_DUAL_SCREEN, true) ? secondaryDisplay() : null;
        if (settingsDisplay.active()) {
            if (!settingsOnPrimary && settingsDisplay.on(secondary)) {
                updateSettingsUi();
                return;
            }
            showSettingsOnPrimary();
        }
        if (secondary == null || settingsOnPrimary) {
            updateSettingsUi();
            return;
        }

        saveChoices();
        if (!settingsDisplay.show(this, secondary, this::buildSecondarySettings, this::showSettingsOnPrimary)) {
            showSettingsOnPrimary();
            return;
        }
        settingsHost.removeAllViews();
        refreshFolder();
        updateSettingsUi();
    }

    private View buildSecondarySettings(Presentation presentation) {
        View panel = buildSettings(UiWords.display(presentation.getContext(), uiLanguage), false);
        panel.setBackground(appearance.backdrop(presentation.getContext()));
        panel.setClipToOutline(true);
        return panel;
    }

    private void showSettingsOnPrimary() {
        if (settingsDisplay.active()) {
            saveChoices();
            settingsDisplay.dismiss();
        }
        settingsHost.removeAllViews();
        settingsHost.addView(buildSettings(this, true));
        refreshFolder();
        updateSettingsUi();
    }

    private View buildSettings(Context context, boolean primary) {
        spinners.clear();
        checks.clear();
        View panel = LayoutInflater.from(context).inflate(R.layout.launcher_settings, null);
        settingsPanel = panel;
        Button back = panel.findViewById(R.id.launcher_settings_back);
        back.setTextColor(appearance.color(context, R.color.launcher_accent));
        back.setBackground(appearance.ripple(context, null));
        back.setVisibility(primary ? View.VISIBLE : View.GONE);
        back.setOnClickListener(v -> openPrimarySettings(false));
        tabs = new LauncherTabs(panel, appearance, title -> {
            settingsTab = title;
            plugins.select(title == R.string.launcher_plugins);
        });
        folderStatus = panel.findViewById(R.id.launcher_status);
        LinearLayout game = tabs.add(R.string.launcher_game_files);
        folderText = text(game, "", 14, R.color.launcher_ink);
        folderText.setSingleLine(true);
        folderText.setEllipsize(TextUtils.TruncateAt.MIDDLE);
        folderButton(game, R.string.launcher_select_folder, v -> chooseFolder(REQ_FOLDER));

        LinearLayout saves = tabs.add(R.string.launcher_saves_settings);
        savesFolderText = text(saves, "", 14, R.color.launcher_ink);
        folderButton(saves, R.string.launcher_choose_saves, v -> chooseFolder(REQ_SAVES_FOLDER));
        resetSavesFolder = folderButton(saves, R.string.launcher_reset_saves, v -> {
            if (preparingSaves) return;
            prefs.edit().remove(OblivionActivity.EXTRA_SAVES_DIR).apply();
            refreshFolder();
        });

        LinearLayout display = tabs.add(R.string.launcher_display_settings);
        LinearLayout main = display;
        text(main, getText(R.string.launcher_main_display), 18, R.color.launcher_accent);
        Spinner aspect = spinner(main, "aspect", getString(R.string.launcher_aspect), words.choices(LauncherSettings.aspects(screen())), LauncherSettings.SCREEN);
        aspect.getLayoutParams().width = dp(context, 166);
        int[][] initialModes = modes(aspect.getSelectedItemPosition());
        int initialMode = prefs.contains("render_height")
                ? LauncherSettings.matchMode(initialModes, prefs.getInt("render_height", 0))
                : Math.max(0, Math.min(prefs.getInt("res", 0), initialModes.length - 1));
        Spinner resolution = spinnerField(main, getString(R.string.launcher_resolution), LauncherSettings.modeNames(initialModes));
        resolution.getLayoutParams().width = dp(context, 166);
        resolution.setSelection(initialMode);
        spinners.put("res", resolution);
        aspect.setOnItemSelectedListener(new AdapterView.OnItemSelectedListener() {
            private int previousAspect = aspect.getSelectedItemPosition();
            @Override public void onItemSelected(AdapterView<?> parent, View view, int position, long id) {
                if (position == previousAspect || parent != spinners.get("aspect")) return;
                int height = selectedHeight(previousAspect);
                int[][] next = modes(position);
                setSpinnerItems(resolution, LauncherSettings.modeNames(next));
                resolution.setSelection(LauncherSettings.matchMode(next, height));
                previousAspect = position;
            }
            @Override public void onNothingSelected(AdapterView<?> parent) {}
        });
        Spinner frameLimit = spinner(main, LauncherSettings.FRAME_LIMIT, getString(R.string.launcher_frame_limit),
                words.choices(LauncherSettings.frameLimitNames()), 0);
        frameLimit.getLayoutParams().width = dp(context, 166);
        check(main, "vsync", getString(R.string.launcher_sync), true);
        check(main, FpsOverlay.ENABLED, getString(R.string.launcher_fps), true);
        secondScreenToggle = checkbox(display, getString(R.string.launcher_display_auto));
        secondScreenStatus = text(display, "", 14, R.color.launcher_muted);
        secondScreenToggle.setOnClickListener(v -> {
            boolean checked = ((CheckBox) v).isChecked();
            prefs.edit().putBoolean(OblivionActivity.EXTRA_DUAL_SCREEN, checked).apply();
            if (!checked && settingsDisplay.active()) settingsOnPrimary = true;
            updateSettingsDisplay();
        });

        drivers = new DriverPanel(this, display);
        LinearLayout duo = tabs.add(R.string.launcher_duo_settings);
        journalMode = spinner(duo, OblivionActivity.EXTRA_JOURNAL_MODE,
                getString(R.string.launcher_journal_mode), new String[]{
                        getString(DuoJournalMode.LIVE.label), getString(DuoJournalMode.PAUSED.label)
                }, DuoJournalMode.LIVE.id);
        journalMode.getLayoutParams().width = dp(context, 168);
        disableNativeJournal = check(duo, OblivionActivity.EXTRA_DISABLE_NATIVE_JOURNAL,
                getString(R.string.launcher_disable_native_journal), false);
        journalHelp = text(duo, "", 13, R.color.launcher_muted);
        journalMode.setOnItemSelectedListener(new AdapterView.OnItemSelectedListener() {
            @Override public void onItemSelected(AdapterView<?> parent, View view, int position, long id) {
                if (parent == journalMode) updateJournalOptions(secondScreenToggle.isChecked());
            }
            @Override public void onNothingSelected(AdapterView<?> parent) {}
        });
        updateJournalOptions(secondScreenToggle.isChecked());
        themeSpinner = null;
        if (!obuiPacks.isEmpty()) {
            String[] names = obuiPacks.stream().map(pack -> pack.name).toArray(String[]::new);
            themeSpinner = spinnerField(duo, getString(R.string.launcher_hud_theme), names);
            ObuiPack saved = ObuiPack.select(obuiPacks, prefs.getString(OblivionActivity.EXTRA_HUD_THEME, null));
            themeSpinner.setSelection(obuiPacks.indexOf(saved));
            String extra = prefs.getString(ObuiFolders.EXTRA_FOLDER, null);
            folderButton(duo, R.string.launcher_choose_themes, v -> chooseFolder(REQ_THEME_FOLDER));
            if (extra != null) {
                boolean readable = new File(extra).canRead();
                text(duo, readable ? extra : getString(R.string.launcher_themes_missing, extra), 14,
                        readable ? R.color.launcher_muted : R.color.launcher_error);
                folderButton(duo, R.string.launcher_reset_themes, v -> {
                    prefs.edit().remove(ObuiFolders.EXTRA_FOLDER).apply();
                    refreshThemes();
                });
            }
            folderButton(duo, R.string.launcher_refresh_themes, v -> refreshThemes());
            themeSpinner.setOnItemSelectedListener(new AdapterView.OnItemSelectedListener() {
                @Override public void onItemSelected(AdapterView<?> parent, View view, int position, long id) {
                    if (parent == themeSpinner) useTheme(obuiPacks.get(position));
                }

                @Override public void onNothingSelected(AdapterView<?> parent) {}
            });
        } else {
            text(duo, getText(R.string.launcher_themes_unavailable), 14, R.color.launcher_muted);
        }

        LinearLayout graphics = tabs.add(R.string.launcher_graphics_settings);
        check(graphics, "skipvid", getString(R.string.launcher_skip), true);
        check(graphics, "menu_movie", getString(R.string.launcher_movie), true);
        Spinner quality = spinnerField(graphics, getString(R.string.launcher_quality), words.choices(GraphicsControls.names()));
        quality.getLayoutParams().width = dp(context, 166);
        spinner(graphics, "effect", getString(R.string.launcher_effects), words.choices(LauncherSettings.EFFECTS), LauncherSettings.effect(prefs));
        spinner(graphics, "aa", getString(R.string.launcher_aa), words.choices(LauncherSettings.AA), 0);
        TextView hdrNote = text(graphics, getString(R.string.launcher_hdr_note), 13, R.color.launcher_muted);
        spinner(graphics, "texq", getString(R.string.launcher_textures), words.choices(LauncherSettings.TEXQ), 1);
        spinner(graphics, "shadow", getString(R.string.launcher_shadow), words.choices(LauncherSettings.SHADOW), 0);
        spinner(graphics, "fade", getString(R.string.launcher_fade), words.choices(LauncherSettings.FADE), 0);
        check(graphics, "shadows", getString(R.string.launcher_actors), false);
        check(graphics, "grass", getString(R.string.launcher_grass), false);
        check(graphics, "water", getString(R.string.launcher_water), false);
        boolean distant = prefs.getBoolean("distant", true);
        check(graphics, "land", getString(R.string.launcher_land), distant);
        check(graphics, "buildings", getString(R.string.launcher_buildings), distant);
        check(graphics, "trees", getString(R.string.launcher_trees), distant);
        check(graphics, OblivionActivity.EXTRA_FRAME_STATS, getString(R.string.launcher_log), false);
        new GraphicsControls(quality, hdrNote, spinners, checks, () -> {
            ActivityManager.MemoryInfo info = new ActivityManager.MemoryInfo();
            getSystemService(ActivityManager.class).getMemoryInfo(info);
            int[] size = modes(sel("aspect"))[sel("res")];
            return GraphicsPreset.recommended(info.totalMem, size[0], size[1]);
        });

        LinearLayout controls = tabs.add(R.string.launcher_control_settings);
        check(controls, "touch", getString(R.string.launcher_touch), false);
        check(controls, "nintendo", getString(R.string.launcher_nintendo), false);
        check(controls, "native_pad", getString(R.string.launcher_native_pad), true);
        spinner(controls, "pad_prompts", getString(R.string.launcher_prompts),
                new String[]{getString(R.string.launcher_automatic), "Xbox", "Nintendo", "PlayStation"}, 0);

        LinearLayout languages = tabs.add(R.string.launcher_languages);
        String[] languageNames = GameText.LANGUAGES.clone();
        languageNames[0] = getString(R.string.launcher_automatic);
        Spinner selector = spinner(languages, GameText.LANGUAGE, getString(R.string.launcher_language),
                languageNames, UiWords.choice(prefs));
        selector.getLayoutParams().width = dp(context, 184);
        text(languages, getText(R.string.launcher_language_help), 14, R.color.launcher_muted);
        selector.setOnItemSelectedListener(new AdapterView.OnItemSelectedListener() {
            private int previous = selector.getSelectedItemPosition();
            @Override public void onNothingSelected(AdapterView<?> parent) {}
            @Override public void onItemSelected(AdapterView<?> parent, View view, int position, long id) {
                if (position == previous || parent != spinners.get(GameText.LANGUAGE)) return;
                previous = position;
                selector.post(() -> {
                    if (selector != spinners.get(GameText.LANGUAGE) || isFinishing() || isDestroyed()) return;
                    saveChoices();
                    refreshLanguage();
                });
            }
        });

        LinearLayout mods = tabs.add(R.string.launcher_plugins);
        plugins = new LauncherPlugins(this, mods, tabs.button(R.string.launcher_plugins), appearance);
        playButton = panel.findViewById(R.id.launcher_play);
        playButton.setOnClickListener(v -> play());
        return panel;
    }

    /* Storage: the app targets API 29 with legacy storage, so the normal
     * "allow access to files" prompt gives the game plain file access. Only
     * if this Android ignores legacy storage and the folder still can't be
     * read is all-files access asked for (once, automatically). */
    private boolean hasStorage() {
        return checkSelfPermission(Manifest.permission.READ_EXTERNAL_STORAGE) == PackageManager.PERMISSION_GRANTED
                || (Build.VERSION.SDK_INT >= 30 && Environment.isExternalStorageManager());
    }

    private void requestStorage() {
        requestPermissions(new String[] {Manifest.permission.READ_EXTERNAL_STORAGE,
                Manifest.permission.WRITE_EXTERNAL_STORAGE}, REQ_PERM);
    }

    @Override
    public void onRequestPermissionsResult(int req, String[] perms, int[] res) {
        super.onRequestPermissionsResult(req, perms, res);
        if (req != REQ_PERM) return;
        boolean ok = hasStorage();
        if (ok) refreshThemes();
        if (ok && pendingPicker != 0) openPicker(pendingPicker);
        else if (ok && pendingPlay) play();
        pendingPicker = 0;
        pendingPlay = false;
        refreshFolder();
    }

    /* folder exists but its files can't be read: legacy storage was refused */
    private boolean unreadable(List<String> bad) {
        for (String b : bad) if (b.startsWith("cannot read")) return true;
        return false;
    }

    private boolean hasAllFiles() {
        return Build.VERSION.SDK_INT < 30 || Environment.isExternalStorageManager();
    }

    private void requestAllFiles() {
        try {
            Intent i = new Intent(Settings.ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION,
                    Uri.parse("package:" + getPackageName()));
            startActivity(i);
        } catch (Exception e) {
            startActivity(new Intent(Settings.ACTION_MANAGE_ALL_FILES_ACCESS_PERMISSION));
        }
    }

    private void chooseFolder(int request) {
        if (preparingSaves || writingPlugins) return;
        if (hasStorage()) openPicker(request);
        else {
            pendingPicker = request;
            requestStorage();
        }
    }

    private void openPicker(int request) {
        startActivityForResult(new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE), request);
    }

    @Override
    protected void onActivityResult(int req, int res, Intent data) {
        super.onActivityResult(req, res, data);
        if (req == DriverPanel.PICK) {
            if (res == RESULT_OK && data != null && data.getData() != null) drivers.importFrom(data.getData());
            return;
        }
        if ((req != REQ_FOLDER && req != REQ_SAVES_FOLDER && req != REQ_THEME_FOLDER) || res != RESULT_OK
                || data == null || data.getData() == null) return;
        String path = treeToPath(data.getData());
        if (path == null) {
            new AlertDialog.Builder(this).setMessage(R.string.launcher_folder_type_error)
                    .setPositiveButton(android.R.string.ok, null).show();
            return;
        }
        if (req == REQ_THEME_FOLDER) {
            File folder = new File(path);
            if (!folder.isDirectory() || !folder.canRead()) {
                new AlertDialog.Builder(this).setMessage(getString(R.string.launcher_themes_missing, path))
                        .setPositiveButton(android.R.string.ok, null).show();
                return;
            }
            prefs.edit().putString(ObuiFolders.EXTRA_FOLDER, path).apply();
            refreshThemes();
            return;
        }
        boolean saveFolder = req == REQ_SAVES_FOLDER;
        prefs.edit().putString(saveFolder ? OblivionActivity.EXTRA_SAVES_DIR : "folder", path).apply();
        refreshFolder();
        if (!saveFolder && UiWords.choice(prefs) == 0) refreshLanguage();
        if (!askedAllFiles && !hasAllFiles()) {
            File chosen = new File(path);
            boolean inaccessible = saveFolder ? !chosen.canRead() || !chosen.canWrite() : unreadable(GameFiles.checkFolder(path, prefs));
            if (inaccessible) {
                askedAllFiles = true;
                requestAllFiles();
            }
        }
    }

    /* content://...tree/primary:Games/Oblivion -> /storage/emulated/0/Games/Oblivion */
    private static String treeToPath(Uri tree) {
        if (!"com.android.externalstorage.documents".equals(tree.getAuthority())) return null;
        String id;
        try { id = DocumentsContract.getTreeDocumentId(tree); } catch (Exception e) { return null; }
        int c = id.indexOf(':');
        if (c < 0) return null;
        String vol = id.substring(0, c), rel = id.substring(c + 1);
        String base = vol.equalsIgnoreCase("primary") ? Environment.getExternalStorageDirectory().getPath()
                : "/storage/" + vol;
        return rel.isEmpty() ? base : base + "/" + rel;
    }

    private void refreshLanguage() {
        if (!changingLanguage && !uiLanguage.equals(UiWords.launcherLanguage(prefs))) {
            changingLanguage = true;
            recreate();
        }
    }

    private void refreshFolder() {
        String path = prefs.getString("folder", null);
        folderText.setVisibility(path == null ? View.GONE : View.VISIBLE);
        folderText.setText(path);
        savesFolderText.setText(savesDirectory().getPath());
        resetSavesFolder.setVisibility(prefs.contains(OblivionActivity.EXTRA_SAVES_DIR) ? View.VISIBLE : View.GONE);
        List<String> problems = GameFiles.checkFolder(path, prefs);
        boolean ready = problems.isEmpty();
        if (preparingSaves) {
            showStatus(getText(R.string.launcher_preparing_saves), R.color.launcher_muted, true);
        } else if (path == null) {
            showStatus(getText(R.string.launcher_folder_help), R.color.launcher_muted, false);
        } else {
            showStatus(ready ? getText(R.string.launcher_ready) : String.join("\n", problems.stream().map(words::problem).toArray(String[]::new)),
                    ready ? R.color.launcher_success : R.color.launcher_error, !ready);
        }
        plugins.update(path, ready, preparingSaves || writingPlugins);
        if (tabs.active() == null || (!ready && settingsTab == R.string.launcher_plugins)) {
            tabs.restore(settingsTab);
        }
        playButton.setEnabled(ready && !preparingSaves && !writingPlugins);
        primaryPlayButton.setText(ready ? R.string.launcher_play : R.string.launcher_select_folder);
        primaryPlayButton.setEnabled(!preparingSaves && !writingPlugins);
        appearance.styleButton(playButton, true);
        appearance.styleButton(primaryPlayButton, true);
    }

    private File savesDirectory() {
        String path = prefs.getString(OblivionActivity.EXTRA_SAVES_DIR, null);
        return path == null ? OblivionSaves.directory() : new File(path);
    }

    private void showStatus(CharSequence message, int color, boolean onHome) {
        folderStatus.setText(message);
        folderStatus.setTextColor(appearance.color(folderStatus.getContext(), color));
        homeStatus.setVisibility(onHome ? View.VISIBLE : View.GONE);
        if (onHome) {
            homeStatus.setText(message);
            homeStatus.setTextColor(appearance.color(this, color));
        }
    }

    void saveChoices() {
        SharedPreferences.Editor e = prefs.edit();
        e.putInt("render_height", selectedHeight(sel("aspect")));
        for (Map.Entry<String, Spinner> s : spinners.entrySet()) e.putInt(s.getKey(), s.getValue().getSelectedItemPosition());
        for (Map.Entry<String, CheckBox> c : checks.entrySet()) e.putBoolean(c.getKey(), c.getValue().isChecked());
        e.apply();
    }

    private int sel(String k) { return spinners.get(k).getSelectedItemPosition(); }

    private int selectedHeight(int aspect) {
        int index = sel("res");
        int[][] available = modes(aspect);
        return index > 0 && index < available.length ? available[index][1] : 0;
    }

    boolean beginPluginWrite() {
        if (writingPlugins || preparingSaves || isFinishing()) return false;
        writingPlugins = true;
        refreshFolder();
        return true;
    }

    void endPluginWrite() {
        writingPlugins = false;
        if (!isDestroyed() && !isFinishing()) refreshFolder();
    }

    private void play() {
        if (isFinishing() || preparingSaves || !playButton.isEnabled()) return;
        if (!hasStorage()) { pendingPlay = true; requestStorage(); return; }
        saveChoices();
        GameLaunch launch;
        try {
            launch = GameLaunch.prepare(this, prefs, modes(sel("aspect"))[sel("res")], savesDirectory());
        } catch (IOException | RuntimeException ex) {
            showStatus(getString(R.string.launcher_write_error, ex.getLocalizedMessage()), R.color.launcher_error, true);
            return;
        }
        preparingSaves = true;
        refreshFolder();
        new Thread(() -> {
            Exception failure = null;
            try {
                launch.prepareFiles();
            } catch (IOException | SecurityException e) {
                failure = e;
            }
            Exception result = failure;
            runOnUiThread(() -> {
                if (isFinishing() || isDestroyed()) return;
                preparingSaves = false;
                if (result != null) {
                    refreshFolder();
                    showStatus(getString(R.string.launcher_saves_error, result.getLocalizedMessage()), R.color.launcher_error, true);
                    return;
                }
                // Release the secondary display before the game attaches its HUD.
                if (settingsDisplay.active()) showSettingsOnPrimary();
                ActivityOptions options = ActivityOptions.makeBasic().setLaunchDisplayId(Display.DEFAULT_DISPLAY);
                startActivity(launch.intent, options.toBundle());
                finish();
            });
        }, "OblivionSaves").start();
    }

}
