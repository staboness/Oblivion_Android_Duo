package com.tj.oblivion;

enum DuoJournalMode {
    LIVE(0, R.string.launcher_journal_live),
    PAUSED(1, R.string.launcher_journal_paused);

    final int id;
    final int label;

    DuoJournalMode(int id, int label) {
        this.id = id;
        this.label = label;
    }

    static DuoJournalMode fromId(int id) {
        return id == PAUSED.id ? PAUSED : LIVE;
    }

    boolean allowsDisableNative() { return this == LIVE; }
}
