package com.tj.oblivion;

import android.content.Context;
import android.content.SharedPreferences;
import android.content.res.Configuration;
import android.view.ContextThemeWrapper;
import java.io.File;
import java.util.HashMap;
import java.util.Locale;
import java.util.Map;

/** UI only. Keep the system locale, PC file encoding and mod names independent. */
final class UiWords {
    private final Map<String, String> labels = new HashMap<>();

    UiWords(Context context, String language) {
        Context localized = localized(context, language);
        for (String line : localized.getResources().getStringArray(R.array.duo_terms)) {
            int sep = line.indexOf('|');
            labels.put(line.substring(0, sep), line.substring(sep + 1));
        }
    }

    static int choice(SharedPreferences prefs) {
        int legacy = prefs.getInt("journal_language", 0);
        return prefs.getInt(GameText.LANGUAGE, legacy > 0 && legacy + 1 < GameText.LANGUAGES.length ? legacy + 1 : 0);
    }

    static String launcherLanguage(SharedPreferences prefs) {
        String path = prefs.getString("folder", null);
        int selected = choice(prefs);
        String detected = selected == 0 && path != null ? GameLanguage.detect(new File(path)) : null;
        return new GameText(GameText.resolveTag(selected, detected, Locale.getDefault())).language;
    }

    static Context localized(Context base, String language) {
        Configuration change = new Configuration();
        change.setLocale(Locale.forLanguageTag(language));
        return base.createConfigurationContext(change);
    }

    static Context display(Context base, String language) {
        ContextThemeWrapper wrapper = new ContextThemeWrapper(base, R.style.OblivionLauncherTheme);
        Configuration change = new Configuration();
        change.setLocale(Locale.forLanguageTag(language));
        wrapper.applyOverrideConfiguration(change);
        return wrapper;
    }

    String text(String key) { return labels.getOrDefault(key, key); }

    String[] choices(String[] values) {
        String[] result = values.clone();
        for (int i = 0; i < values.length; i++) {
            String s = result[i];
            result[i] = s.startsWith("Auto (") ? text("Auto") + s.substring(4) : text(s);
        }
        return result;
    }

    String problem(String value) {
        if (value.startsWith("Unsupported Oblivion.exe build"))
            return text("Unsupported Oblivion.exe build") + " · Steam 1.2.0.416 · " + value.substring(value.indexOf("SHA-1"), value.length()-1);
        if (value.endsWith(" missing") && !value.equals("Data folder missing"))
            return text("Missing") + " · " + value.substring(0, value.length() - 8);
        if (value.startsWith("cannot read ") && !value.equals("cannot read the Data folder"))
            return text("Cannot read") + " · " + value.substring(12);
        return text(value);
    }

    String travel(String title) {
        String plain = android.text.Html.fromHtml(title, android.text.Html.FROM_HTML_MODE_COMPACT).toString().trim();
        if (plain.startsWith("Travel to ") && plain.endsWith("?"))
            return text("Travel to %s?").replace("%s", android.text.TextUtils.htmlEncode(plain.substring(10, plain.length()-1)));
        return title;
    }
}
