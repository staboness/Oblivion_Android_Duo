package com.tj.oblivion;

import android.app.Presentation;
import android.content.Context;
import android.view.Display;
import android.view.View;
import android.view.ViewGroup;
import android.view.WindowManager;
import java.util.function.Function;

/** Owns the secondary-display settings window; the Activity owns its views and choices. */
final class LauncherDisplay {
    private Presentation presentation;

    boolean active() { return presentation != null; }

    boolean on(Display display) {
        return active() && display != null && display.getDisplayId() == presentation.getDisplay().getDisplayId();
    }

    boolean show(Context context, Display display, Function<Presentation, View> build, Runnable onDismiss) {
        Presentation next = new Presentation(context, display, R.style.OblivionLauncherTheme);
        next.setContentView(build.apply(next));
        next.setCancelable(false);
        next.setOnDismissListener(ignored -> {
            if (presentation == next) onDismiss.run();
        });
        try {
            next.show();
        } catch (WindowManager.InvalidDisplayException e) {
            return false;
        }
        next.getWindow().setLayout(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT);
        presentation = next;
        return true;
    }

    void replaceContent(Function<Presentation, View> build) {
        if (active()) presentation.setContentView(build.apply(presentation));
    }

    void dismiss() {
        Presentation old = presentation;
        presentation = null;
        if (old != null) old.dismiss();
    }
}
