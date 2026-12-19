package com.tj.oblivion;

import android.Manifest;
import android.app.Activity;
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
import android.view.LayoutInflater;
import android.view.View;
import android.view.ViewGroup;
import android.view.WindowManager;
import android.widget.AdapterView;
import android.widget.ArrayAdapter;
import android.widget.Button;
import android.widget.CheckBox;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.Spinner;
import android.widget.TextView;
import java.io.BufferedReader;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStreamReader;
import java.io.OutputStreamWriter;
import java.io.Writer;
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
    private static final int REQ_FOLDER = 1, REQ_PERM = 2, REQ_SAVES_FOLDER = 3;
    private static final String STATE_PENDING_PICKER = "pending_picker";
    private static final String STATE_SETTINGS_ON_PRIMARY = "settings_on_primary";
    private static final String EXTRA_PRIMARY_DISPLAY_REQUESTED = "primary_display_requested";
    private SharedPreferences prefs;
    private TextView folderText, folderStatus, homeStatus, savesFolderText, secondScreenStatus;
    private Button playButton;
    private Button resetSavesFolder;
    private int pendingPicker;
    private boolean pendingPlay;
    private boolean askedAllFiles;
    private boolean preparingSaves;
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
    private View duoSettingsGroup;
    private Spinner journalMode;
    private CheckBox disableNativeJournal;
    private TextView journalHelp;
    private Button primaryPlayButton, settingsDisplayButton;
    private boolean settingsOnPrimary;
    private DisplayManager displayManager;
    private Presentation settingsPresentation;
    private final DisplayManager.DisplayListener displayListener = new DisplayManager.DisplayListener() {
        @Override public void onDisplayAdded(int id) { updateSettingsDisplay(); }
        @Override public void onDisplayRemoved(int id) { updateSettingsDisplay(); }
        @Override public void onDisplayChanged(int id) { updateSettingsDisplay(); }
    };

    /* option key -> labels, and the INI values each label stands for */
    private static final int[] MODE_HEIGHTS = {1080, 900, 720, 648, 576, 540, 480, 432, 360, 288, 270, 216, 180, 144, 108};

    // Aspect ratio of the picture. Very wide phones (20:9 and up) show the game
    // at 16:9 or so with black bars instead of stretching its UI to the edges.
    private static final String[] ASPECTS = {"16:9", "16:10", "4:3", "21:9", "Screen"};
    private static final int[][] ASPECT_V = {{16, 9}, {16, 10}, {4, 3}, {21, 9}, {0, 0}};

    private int[] screen() {
        Point sz = new Point();
        getWindowManager().getDefaultDisplay().getRealSize(sz);
        return new int[]{Math.max(sz.x, sz.y), Math.min(sz.x, sz.y)};
    }

    // Must match bridge_scaled_mode in runtime/d3d9_bridge.cpp: the game only
    // accepts a size from the display mode list.
    private int[][] modes(int aspect) {
        int[] s = screen();
        int w = s[0], h = s[1];
        int an = ASPECT_V[aspect][0], ad = ASPECT_V[aspect][1];
        if (an == 0) { an = w; ad = h; }
        int top = (int) Math.min(h, (long) w * ad / an);
        java.util.ArrayList<int[]> l = new java.util.ArrayList<>();
        l.add(new int[]{(int) ((long) top * an / ad) & ~1, top});
        for (int mh : MODE_HEIGHTS)
            if (mh < top) l.add(new int[]{(int) ((long) mh * an / ad) & ~1, mh});
        return l.toArray(new int[0][]);
    }

    private static String[] modeNames(int[][] m) {
        String[] r = new String[m.length];
        for (int i = 0; i < m.length; i++) r[i] = m[i][0] + " x " + m[i][1];
        return r;
    }

    private int defaultMode(int[][] m) {
        for (int i = 0; i < m.length; i++) if (m[i][1] <= 540) return i;
        return m.length - 1;
    }
    private static final String[] AA = {"Off", "2x", "4x"};
    private static final int[] AA_V = {0, 2, 4};          // iMultiSample
    private static final String[] TEXQ = {"Small", "Medium", "Large"};
    private static final int[] TEXQ_V = {2, 1, 0};        // iTexMipMapSkip
    private static final String[] SHADOW = {"Low", "Medium", "High"};
    private static final int[] SHADOW_V = {512, 1024, 2048}; // iShadowMapResolution
    private static final String[] FADE = {"Short", "Medium", "Far"};
    private static final String[][] FADE_V = {{"2.0", "1.5"}, {"5.0", "3.0"}, {"10.0", "6.0"}};  // objects/items, actors

    @Override
    protected void onCreate(Bundle b) {
        super.onCreate(b);
        prefs = getSharedPreferences("launcher", MODE_PRIVATE);
        displayManager = getSystemService(DisplayManager.class);
        settingsOnPrimary = b != null && b.getBoolean(STATE_SETTINGS_ON_PRIMARY);
        if (b != null) pendingPicker = b.getInt(STATE_PENDING_PICKER);
        try {
            obuiPacks = ObuiLibrary.scan(getAssets());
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
        if (displayManager != null) displayManager.unregisterDisplayListener(displayListener);
        if (settingsPresentation != null) showSettingsOnPrimary();
        else saveChoices();
        super.onStop();
    }

    @Override
    public void onBackPressed() {
        if (settingsOnPrimary) openPrimarySettings(false);
        else super.onBackPressed();
    }

    private static int dp(Context context, int value) {
        return Math.round(TypedValue.applyDimension(
                TypedValue.COMPLEX_UNIT_DIP, value, context.getResources().getDisplayMetrics()));
    }

    private TextView text(LinearLayout parent, CharSequence value, int size, int color) {
        TextView label = new TextView(parent.getContext());
        label.setText(value);
        label.setTextSize(size);
        label.setTypeface(Typeface.SERIF);
        label.setTextColor(appearance.color(parent.getContext(), color));
        parent.addView(label);
        return label;
    }

    private LinearLayout group(LinearLayout parent, int title, boolean initiallyOpen) {
        View group = LayoutInflater.from(parent.getContext()).inflate(R.layout.launcher_settings_group, parent, false);
        Button heading = group.findViewById(R.id.launcher_group_title);
        group.setBackground(appearance.group(parent.getContext()));
        heading.setTextColor(appearance.color(parent.getContext(), R.color.launcher_accent));
        heading.setBackground(appearance.ripple(parent.getContext(), null));
        LinearLayout body = group.findViewById(R.id.launcher_group_body);
        String key = "expanded:" + getResources().getResourceEntryName(title);
        setGroupExpanded(heading, body, title, prefs.getBoolean(key, initiallyOpen));
        heading.setOnClickListener(v -> {
            boolean expanded = body.getVisibility() != View.VISIBLE;
            setGroupExpanded(heading, body, title, expanded);
            prefs.edit().putBoolean(key, expanded).apply();
        });
        parent.addView(group);
        return body;
    }

    private void setGroupExpanded(Button heading, LinearLayout body, int title, boolean expanded) {
        heading.setText(getString(expanded ? R.string.launcher_group_open : R.string.launcher_group_closed, getText(title)));
        if (Build.VERSION.SDK_INT >= 30) {
            heading.setContentDescription(getText(title));
            heading.setStateDescription(getText(expanded ? R.string.launcher_expanded : R.string.launcher_collapsed));
        }
        body.setVisibility(expanded ? View.VISIBLE : View.GONE);
    }

    private void setSpinnerItems(Spinner spinner, String[] items) {
        ArrayAdapter<String> adapter = new ArrayAdapter<String>(
                spinner.getContext(), R.layout.launcher_choice, items) {
            @Override
            public View getView(int position, View recycled, ViewGroup parent) {
                return colorChoice(super.getView(position, recycled, parent));
            }

            @Override
            public View getDropDownView(int position, View recycled, ViewGroup parent) {
                return colorChoice(super.getDropDownView(position, recycled, parent));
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

    private Spinner spinnerField(LinearLayout parent, String label, String[] items) {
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

    private Button folderButton(LinearLayout parent, int label, View.OnClickListener action) {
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

    private CheckBox checkbox(LinearLayout parent, String label) {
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
            applyTheme(ObuiLibrary.load(obuiPacks, pack.id));
        });
    }

    private void refreshThemes() {
        try {
            saveChoices();
            obuiPacks = ObuiLibrary.scan(getAssets());
            applyTheme(ObuiLibrary.load(obuiPacks, prefs.getString(OblivionActivity.EXTRA_HUD_THEME, null)));
        } catch (IOException e) {
            Log.w("OblivionLauncher", "Could not refresh themes", e);
        }
    }

    private void applyTheme(ObuiPack pack) {
        prefs.edit().putString(OblivionActivity.EXTRA_HUD_THEME, pack.id).apply();
        appearance = pack.appearance;
        appliedTheme = pack.id;
        View scroll = settingsPanel.findViewById(R.id.launcher_settings_scroll);
        int position = scroll.getScrollY();
        styleHome();
        if (settingsPresentation == null) {
            showSettingsOnPrimary();
        } else {
            settingsPresentation.setContentView(buildSecondarySettings(settingsPresentation));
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
        boolean onPrimary = settingsOnPrimary && settingsPresentation == null;
        homePage.setVisibility(onPrimary ? View.GONE : View.VISIBLE);
        settingsHost.setVisibility(onPrimary ? View.VISIBLE : View.GONE);
        settingsDisplayButton.setVisibility(settingsPresentation == null ? View.VISIBLE : View.GONE);
        boolean available = secondaryDisplay() != null;
        boolean dual = prefs.getBoolean(OblivionActivity.EXTRA_DUAL_SCREEN, available);
        secondScreenToggle.setChecked(dual);
        duoSettingsGroup.setVisibility(dual ? View.VISIBLE : View.GONE);
        updateJournalOptions(dual);
        secondScreenStatus.setText(!dual ? R.string.launcher_display_single
                : available ? R.string.launcher_display_detected : R.string.launcher_display_missing);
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
        if (settingsPresentation != null) {
            if (!settingsOnPrimary && secondary != null
                    && secondary.getDisplayId() == settingsPresentation.getDisplay().getDisplayId()) {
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
        Presentation next = new Presentation(this, secondary, R.style.OblivionLauncherTheme);
        next.setContentView(buildSecondarySettings(next));
        next.setCancelable(false);
        next.setOnDismissListener(ignored -> {
            if (settingsPresentation == next) showSettingsOnPrimary();
        });
        try {
            next.show();
        } catch (WindowManager.InvalidDisplayException e) {
            showSettingsOnPrimary();
            return;
        }
        next.getWindow().setLayout(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT);
        settingsHost.removeAllViews();
        settingsPresentation = next;
        refreshFolder();
        updateSettingsUi();
    }

    private View buildSecondarySettings(Presentation presentation) {
        View panel = buildSettings(presentation.getContext(), false);
        panel.setBackground(appearance.backdrop(presentation.getContext()));
        panel.setClipToOutline(true);
        return panel;
    }

    private void showSettingsOnPrimary() {
        if (settingsPresentation != null) {
            saveChoices();
            Presentation old = settingsPresentation;
            settingsPresentation = null;
            old.dismiss();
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
        LinearLayout root = panel.findViewById(R.id.launcher_sections);
        folderStatus = panel.findViewById(R.id.launcher_status);
        LinearLayout game = group(root, R.string.launcher_game_files, !prefs.contains("folder"));
        folderText = text(game, "", 14, R.color.launcher_ink);
        folderText.setSingleLine(true);
        folderText.setEllipsize(TextUtils.TruncateAt.MIDDLE);
        folderButton(game, R.string.launcher_select_folder, v -> chooseFolder(REQ_FOLDER));

        LinearLayout saves = group(root, R.string.launcher_saves_settings, false);
        savesFolderText = text(saves, "", 14, R.color.launcher_ink);
        folderButton(saves, R.string.launcher_choose_saves, v -> chooseFolder(REQ_SAVES_FOLDER));
        resetSavesFolder = folderButton(saves, R.string.launcher_reset_saves, v -> {
            if (preparingSaves) return;
            prefs.edit().remove(OblivionActivity.EXTRA_SAVES_DIR).apply();
            refreshFolder();
        });

        LinearLayout display = group(root, R.string.launcher_display_settings, false);
        secondScreenToggle = checkbox(display, getString(R.string.launcher_display_auto));
        secondScreenStatus = text(display, "", 14, R.color.launcher_muted);
        secondScreenToggle.setOnClickListener(v -> {
            boolean checked = ((CheckBox) v).isChecked();
            prefs.edit().putBoolean(OblivionActivity.EXTRA_DUAL_SCREEN, checked).apply();
            if (!checked && settingsPresentation != null) settingsOnPrimary = true;
            updateSettingsDisplay();
        });

        Spinner aspect = spinner(display, "aspect", "Aspect ratio", ASPECTS, 0);
        int[][] initialModes = modes(aspect.getSelectedItemPosition());
        Spinner resolution = spinner(display, "res", "Resolution", modeNames(initialModes), defaultMode(initialModes));
        aspect.setOnItemSelectedListener(new AdapterView.OnItemSelectedListener() {
            private int previousAspect = aspect.getSelectedItemPosition();

            @Override
            public void onItemSelected(AdapterView<?> parent, View view, int position, long id) {
                if (position == previousAspect) return;
                int[][] oldModes = modes(previousAspect);
                int oldIndex = Math.max(0, Math.min(resolution.getSelectedItemPosition(), oldModes.length - 1));
                int oldHeight = oldModes[oldIndex][1];
                int[][] newModes = modes(position);
                setSpinnerItems(resolution, modeNames(newModes));
                int selected = defaultMode(newModes);
                for (int i = 0; i < newModes.length; i++) {
                    if (newModes[i][1] == oldHeight) selected = i;
                }
                resolution.setSelection(selected);
                previousAspect = position;
            }

            @Override public void onNothingSelected(AdapterView<?> parent) {}
        });
        check(display, "vsync", "Vertical sync", true);
        check(display, "skipvid", "Skip startup videos", true);

        LinearLayout duo = group(root, R.string.launcher_duo_settings, false);
        duoSettingsGroup = (View) duo.getParent();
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

        LinearLayout graphics = group(root, R.string.launcher_graphics_settings, false);
        spinner(graphics, "aa", "Antialiasing", AA, 0);
        spinner(graphics, "texq", "Texture size", TEXQ, 1);
        spinner(graphics, "shadow", "Shadow map size", SHADOW, 0);
        spinner(graphics, "fade", "Object fade distance", FADE, 0);
        check(graphics, "shadows", "Actor shadows", false);
        check(graphics, "grass", "Grass", false);
        check(graphics, "water", "Water reflections", false);
        check(graphics, "bloom", "Bloom", false);
        check(graphics, "hdr", "HDR (slow)", false);
        check(graphics, "distant", "Distant land and buildings", true);

        LinearLayout controls = group(root, R.string.launcher_control_settings, false);
        check(controls, OblivionActivity.EXTRA_EMULATOR_INPUT, getString(R.string.launcher_emulator_input), false);
        check(controls, "touch", "Touch controls (disabled in this build: use a controller)", false);
        check(controls, "nintendo", "Nintendo button layout (A/B, X/Y swapped)", false);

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
        if (preparingSaves) return;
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
        if ((req != REQ_FOLDER && req != REQ_SAVES_FOLDER) || res != RESULT_OK
                || data == null || data.getData() == null) return;
        String path = treeToPath(data.getData());
        if (path == null) {
            new AlertDialog.Builder(this).setMessage(R.string.launcher_folder_type_error)
                    .setPositiveButton(android.R.string.ok, null).show();
            return;
        }
        boolean saveFolder = req == REQ_SAVES_FOLDER;
        prefs.edit().putString(saveFolder ? OblivionActivity.EXTRA_SAVES_DIR : "folder", path).apply();
        refreshFolder();
        if (!askedAllFiles && !hasAllFiles()) {
            File chosen = new File(path);
            boolean inaccessible = saveFolder ? !chosen.canRead() || !chosen.canWrite() : unreadable(checkFolder(path));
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

    private static File findCi(File dir, String name) {
        File f = new File(dir, name);
        if (f.exists()) return f;
        String[] l = dir.list();
        if (l != null) for (String s : l) if (s.equalsIgnoreCase(name)) return new File(dir, s);
        return null;
    }

    // SHA-1 of the Steam Oblivion.exe (1.2.0.416) the port was recompiled from:
    // other builds have different code at different addresses and would crash.
    private static final String SHA_OBLIVION_STEAM = "42b5268a3dc938683c3fe9ea6bdac99744ac6121";
    // the same exe with the Steam wrapper removed (tools/unpack_oblivion.py)
    private static final String SHA_OBLIVION_UNPACKED = "0881ee045b332bdab266ecccdd1f2279b89be41d";

    private void checkSha(File f, String want, String name, List<String> bad) {
        String got = sha1(f);
        if (got == null) bad.add("cannot read " + name);
        else if (!got.equals(want)) bad.add(name + " is the wrong version (SHA-1 " + got.substring(0, 8)
                + ", expected " + want.substring(0, 8) + ")");
    }

    /* SHA-1 as hex, cached by path, size and modification time; null if unreadable. */
    private String sha1(File f) {
        String key = "sha1:" + f.getAbsolutePath(), stamp = f.length() + ":" + f.lastModified();
        String cached = prefs.getString(key, null);
        if (cached != null && cached.startsWith(stamp + "=")) return cached.substring(stamp.length() + 1);
        try (java.io.InputStream in = new java.io.FileInputStream(f)) {
            java.security.MessageDigest md = java.security.MessageDigest.getInstance("SHA-1");
            byte[] buf = new byte[1 << 16];
            for (int n; (n = in.read(buf)) > 0; ) md.update(buf, 0, n);
            StringBuilder sb = new StringBuilder();
            for (byte b : md.digest()) sb.append(String.format("%02x", b));
            String hex = sb.toString();
            prefs.edit().putString(key, stamp + "=" + hex).apply();
            return hex;
        } catch (Exception e) {
            return null;
        }
    }

    /* Returns the list of problems with the folder (empty when it is ready). */
    private List<String> checkFolder(String path) {
        List<String> bad = new ArrayList<>();
        if (path == null) { bad.add("no folder chosen"); return bad; }
        File d = new File(path);
        if (!d.isDirectory()) { bad.add("folder not found"); return bad; }
        File data = findCi(d, "Data");
        File esm = data != null ? findCi(data, "Oblivion.esm") : null;
        if (data == null) bad.add("Data folder missing");
        else if (esm == null) bad.add(data.canRead() ? "Data/Oblivion.esm missing" : "cannot read the Data folder");
        else if (!esm.canRead()) bad.add("cannot read Data/Oblivion.esm");
        File exe = findCi(d, "Oblivion.exe");
        if (exe == null) bad.add("Oblivion.exe missing");
        else {
            String got = sha1(exe);
            if (got == null) bad.add("cannot read Oblivion.exe");
            else if (!got.equals(SHA_OBLIVION_STEAM) && !got.equals(SHA_OBLIVION_UNPACKED))
                bad.add("Oblivion.exe is not 1.2.0.416 as tested (SHA-1 " + got.substring(0, 8) + ")");
        }
        for (String n : new String[] {"d3dx9_27.dll", "binkw32.dll"})
            if (findCi(d, n) == null) bad.add(n + " missing");
        return bad;
    }

    private void refreshFolder() {
        String path = prefs.getString("folder", null);
        folderText.setVisibility(path == null ? View.GONE : View.VISIBLE);
        folderText.setText(path);
        savesFolderText.setText(savesDirectory().getPath());
        resetSavesFolder.setVisibility(prefs.contains(OblivionActivity.EXTRA_SAVES_DIR) ? View.VISIBLE : View.GONE);
        List<String> problems = checkFolder(path);
        boolean ready = problems.isEmpty();
        if (preparingSaves) {
            showStatus(getText(R.string.launcher_preparing_saves), R.color.launcher_muted, true);
        } else if (path == null) {
            showStatus(getText(R.string.launcher_folder_help), R.color.launcher_muted, false);
        } else {
            showStatus(ready ? getText(R.string.launcher_ready) : String.join("\n", problems),
                    ready ? R.color.launcher_success : R.color.launcher_error, !ready);
        }
        playButton.setEnabled(ready && !preparingSaves);
        primaryPlayButton.setText(ready ? R.string.launcher_play : R.string.launcher_select_folder);
        primaryPlayButton.setEnabled(!preparingSaves);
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

    private void saveChoices() {
        SharedPreferences.Editor e = prefs.edit();
        for (Map.Entry<String, Spinner> s : spinners.entrySet()) e.putInt(s.getKey(), s.getValue().getSelectedItemPosition());
        for (Map.Entry<String, CheckBox> c : checks.entrySet()) e.putBoolean(c.getKey(), c.getValue().isChecked());
        if (themeSpinner != null && themeSpinner.getSelectedItemPosition() >= 0) {
            e.putString(OblivionActivity.EXTRA_HUD_THEME, obuiPacks.get(themeSpinner.getSelectedItemPosition()).id);
        }
        e.apply();
    }

    private int sel(String k) { return spinners.get(k).getSelectedItemPosition(); }

    private void play() {
        if (isFinishing() || preparingSaves || !playButton.isEnabled()) return;
        if (!hasStorage()) { pendingPlay = true; requestStorage(); return; }
        saveChoices();
        String folder = prefs.getString("folder", null);
        File save = new File(folder, "port/save");
        File iniDir = new File(save, "Documents/My Games/Oblivion");
        iniDir.mkdirs();
        try {
            writePrefs(new File(folder), new File(iniDir, "Oblivion.ini"));
            // the native side builds the same mode list from this aspect (see modes())
            int[] av = ASPECT_V[sel("aspect")];
            try (Writer w = new OutputStreamWriter(new FileOutputStream(new File(save, "display.cfg")))) {
                w.write(av[0] + " " + av[1] + "\n");
            }
            try (Writer w = new OutputStreamWriter(new FileOutputStream(new File(save, "touch.cfg")))) {
                w.write((checks.get("touch").isChecked() ? "1" : "0") + " " + (checks.get("nintendo").isChecked() ? "1" : "0") + "\n");
            }
        } catch (Exception ex) {
            showStatus(getString(R.string.launcher_write_error, ex.getLocalizedMessage()), R.color.launcher_error, true);
            return;
        }
        Intent i = new Intent(this, OblivionActivity.class);
        i.putExtra("game", folder);
        i.putExtra(OblivionActivity.EXTRA_EMULATOR_INPUT, checks.get(OblivionActivity.EXTRA_EMULATOR_INPUT).isChecked());
        i.putExtra(OblivionActivity.EXTRA_DUAL_SCREEN, prefs.getBoolean(OblivionActivity.EXTRA_DUAL_SCREEN, true));
        i.putExtra(OblivionActivity.EXTRA_JOURNAL_MODE, sel(OblivionActivity.EXTRA_JOURNAL_MODE));
        i.putExtra(OblivionActivity.EXTRA_DISABLE_NATIVE_JOURNAL, checks.get(OblivionActivity.EXTRA_DISABLE_NATIVE_JOURNAL).isChecked());
        i.putExtra(OblivionActivity.EXTRA_HUD_THEME, prefs.getString(OblivionActivity.EXTRA_HUD_THEME, null));
        File destination = savesDirectory();
        i.putExtra(OblivionActivity.EXTRA_SAVES_DIR, destination.getPath());
        File legacySaves = destination.equals(OblivionSaves.directory()) ? findCi(iniDir, "Saves") : null;
        preparingSaves = true;
        refreshFolder();
        new Thread(() -> {
            Exception failure = null;
            try {
                OblivionSaves.prepare(destination, legacySaves);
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
                if (settingsPresentation != null) showSettingsOnPrimary();
                ActivityOptions options = ActivityOptions.makeBasic().setLaunchDisplayId(Display.DEFAULT_DISPLAY);
                startActivity(i, options.toBundle());
                finish();
            });
        }, "OblivionSaves").start();
    }

    /* Oblivion.ini: keep what is there, then apply the options. Key names are the
     * ones the exe registers (see runtime/skyrim_shims.c, oblivion_seed_prefs). */
    private void writePrefs(File game, File out) throws Exception {
        LinkedHashMap<String, LinkedHashMap<String, String>> ini = new LinkedHashMap<>();
        readIni(out, ini);
        int[] mode = modes(sel("aspect"))[sel("res")];
        put(ini, "Display", "iSize W", Integer.toString(mode[0]));
        put(ini, "Display", "iSize H", Integer.toString(mode[1]));
        put(ini, "Display", "bFull Screen", "1");
        put(ini, "Display", "iMultiSample", Integer.toString(AA_V[sel("aa")]));
        put(ini, "Display", "iTexMipMapSkip", Integer.toString(TEXQ_V[sel("texq")]));
        put(ini, "Display", "iShadowMapResolution", Integer.toString(SHADOW_V[sel("shadow")]));
        put(ini, "Display", "iPresentInterval", checks.get("vsync").isChecked() ? "1" : "0");
        String sh = checks.get("shadows").isChecked() ? "1" : "0";
        put(ini, "Display", "bDoActorShadows", sh);
        put(ini, "Display", "bShadowsOnGrass", "0");
        put(ini, "Display", "bDoCanopyShadowPass", "0");
        put(ini, "Display", "bDoTallGrassEffect", checks.get("grass").isChecked() ? "1" : "0");
        put(ini, "Grass", "bDrawShaderGrass", checks.get("grass").isChecked() ? "1" : "0");
        String wr = checks.get("water").isChecked() ? "1" : "0";
        put(ini, "Water", "bUseWaterReflections", wr);
        put(ini, "Water", "bUseWaterHiRes", "0");
        put(ini, "BlurShader", "bUseBlurShader", checks.get("bloom").isChecked() ? "1" : "0");
        put(ini, "BlurShaderHDR", "bDoHighDynamicRange", checks.get("hdr").isChecked() ? "1" : "0");
        String dl = checks.get("distant").isChecked() ? "1" : "0";
        put(ini, "LOD", "bDisplayLODLand", dl);
        put(ini, "LOD", "bDisplayLODBuildings", dl);
        put(ini, "LOD", "bDisplayLODTrees", dl);
        String[] f = FADE_V[sel("fade")];
        put(ini, "LOD", "fLODFadeOutMultObjects", f[0]);
        put(ini, "LOD", "fLODFadeOutMultItems", f[0]);
        put(ini, "LOD", "fLODFadeOutMultActors", f[1]);
        put(ini, "General", "bUseMyGamesDirectory", "1");
        put(ini, "Controls", "bBackground Keyboard", "0");
        put(ini, "Controls", "bBackground Mouse", "0");
        if (checks.get("skipvid").isChecked()) {
            put(ini, "General", "sIntroSequence", "");
            put(ini, "General", "sMainMenuMovieIntro", "");
            put(ini, "General", "sMainMenuMovie", "");
            put(ini, "General", "sOblivionIntro", "");
        }
        try (Writer wr2 = new OutputStreamWriter(new FileOutputStream(out))) {
            for (Map.Entry<String, LinkedHashMap<String, String>> s2 : ini.entrySet()) {
                wr2.write("[" + s2.getKey() + "]\r\n");
                for (Map.Entry<String, String> kv : s2.getValue().entrySet()) wr2.write(kv.getKey() + "=" + kv.getValue() + "\r\n");
                wr2.write("\r\n");
            }
        }
    }

    private static void put(LinkedHashMap<String, LinkedHashMap<String, String>> ini, String sec, String k, String v) {
        String sk = sec;
        for (String s : ini.keySet()) if (s.equalsIgnoreCase(sec)) sk = s;
        LinkedHashMap<String, String> m = ini.get(sk);
        if (m == null) ini.put(sk, m = new LinkedHashMap<>());
        String kk = k;
        for (String s : m.keySet()) if (s.equalsIgnoreCase(k)) kk = s;
        m.put(kk, v);
    }

    private static void readIni(File f, LinkedHashMap<String, LinkedHashMap<String, String>> ini) {
        if (!f.exists()) return;
        try (BufferedReader r = new BufferedReader(new InputStreamReader(new FileInputStream(f)))) {
            String sec = "General", line;
            while ((line = r.readLine()) != null) {
                line = line.trim();
                if (line.isEmpty() || line.startsWith(";") || line.startsWith("#")) continue;
                if (line.startsWith("[")) {
                    int e = line.indexOf(']');
                    sec = (e > 0 ? line.substring(1, e) : line.substring(1)).trim();
                    continue;
                }
                int eq = line.indexOf('=');
                if (eq > 0) put(ini, sec, line.substring(0, eq).trim(), line.substring(eq + 1).trim());
            }
        } catch (Exception ignored) {
        }
    }
}
