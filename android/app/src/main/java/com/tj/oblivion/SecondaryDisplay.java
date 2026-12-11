package com.tj.oblivion;

import android.hardware.display.DisplayManager;
import android.view.Display;

final class SecondaryDisplay {
    static Display find(DisplayManager manager, int primaryId) {
        if (manager == null) return null;
        for (Display display : manager.getDisplays(DisplayManager.DISPLAY_CATEGORY_PRESENTATION)) {
            if (display.getDisplayId() != primaryId && display.isValid() && display.getState() != Display.STATE_OFF) {
                return display;
            }
        }
        return null;
    }

    private SecondaryDisplay() {}
}
