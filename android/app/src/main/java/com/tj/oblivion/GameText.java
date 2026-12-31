package com.tj.oblivion;

import java.nio.charset.Charset;

/** PC game data and OBUI chrome can use different languages. */
final class GameText {
    static final String ENCODING = "game_text_encoding", JOURNAL = "journal_language";
    static final String[] ENCODINGS = {"Western (1252)", "Cyrillic (1251)", "Central Europe (1250)"};
    private static final String[] CODE_PAGES = {"windows-1252", "windows-1251", "windows-1250"};
    static final String[] LANGUAGES = {"English", "Русский", "Deutsch", "Français", "Español", "Italiano", "Polski"};
    private static final String[] TAGS = {"en", "ru", "de", "fr", "es", "it", "pl"};

    final Charset charset;
    final String language;

    GameText(int encoding, int journal) {
        String page = CODE_PAGES[encoding >= 0 && encoding < CODE_PAGES.length ? encoding : 0];
        charset = Charset.forName(Charset.isSupported(page) ? page : CODE_PAGES[0]);
        language = TAGS[journal >= 0 && journal < TAGS.length ? journal : 0];
    }
}
