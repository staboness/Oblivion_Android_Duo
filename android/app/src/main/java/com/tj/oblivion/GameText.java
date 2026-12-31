package com.tj.oblivion;

import java.io.File;
import java.nio.charset.Charset;
import java.util.Locale;

/** The launcher makes one choice for both OBUI labels and PC record decoding. */
final class GameText {
    static final String LANGUAGE = "duo_language";
    static final String[] LANGUAGES = {"Automatic", "English", "Русский", "Deutsch", "Français", "Español", "Italiano", "Polski"};
    private static final String[] TAGS = {"", "en", "ru", "de", "fr", "es", "it", "pl"};

    final Charset charset;
    final String language;

    static int resolve(int choice, File game, Locale device) {
        if (choice > 0 && choice < TAGS.length) return choice;
        String detected = GameLanguage.detect(game);
        String tag = detected == null ? device.getLanguage() : detected;
        for (int i = 1; i < TAGS.length; i++) if (TAGS[i].equals(tag)) return i;
        return 1;
    }

    static Charset charsetFor(String tag) {
        String page = "ru".equals(tag) ? "windows-1251" : "pl".equals(tag) ? "windows-1250" : "windows-1252";
        return Charset.forName(Charset.isSupported(page) ? page : "windows-1252");
    }

    GameText(int choice) {
        language = TAGS[choice > 0 && choice < TAGS.length ? choice : 1];
        charset = charsetFor(language);
    }
}
