package com.tj.oblivion;

import java.util.function.BiConsumer;
import java.util.function.Consumer;

/** Watches a system Back press without delaying delivery of the original key to SDL. */
final class BackHold {
    static final long DURATION_MS = 3000;
    private final BiConsumer<Runnable, Long> schedule;
    private final Consumer<Runnable> remove;
    private final Runnable exit;
    private int device;
    private long deadline;
    private Runnable pending;
    private boolean exiting;

    BackHold(BiConsumer<Runnable, Long> schedule, Consumer<Runnable> remove, Runnable exit) {
        this.schedule = schedule;
        this.remove = remove;
        this.exit = exit;
    }

    void down(int id, long downTime, int repeatCount) {
        if (exiting || pending != null || repeatCount != 0) return;
        device = id;
        deadline = downTime + DURATION_MS;
        pending = new Runnable() {
            @Override public void run() {
                if (pending != this) return;
                pending = null;
                exiting = true;
                exit.run();
            }
        };
        schedule.accept(pending, deadline);
    }

    void up(int id, long eventTime, boolean cancelled) {
        if (pending == null || device != id) return;
        if (!cancelled && eventTime >= deadline) pending.run();
        else cancel();
    }

    void cancel() {
        if (pending != null) remove.accept(pending);
        pending = null;
    }
}
