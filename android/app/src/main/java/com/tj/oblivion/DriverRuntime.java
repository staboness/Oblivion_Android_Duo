package com.tj.oblivion;

import android.content.Context;
import android.content.SharedPreferences;
import android.os.Build;
import android.os.Handler;
import android.os.Looper;
import android.util.Log;

import java.io.File;
import java.io.IOException;

/** Runs before SDL_main. The driver cannot be swapped while Vulkan objects exist. */
final class DriverRuntime {
    static final String SELECTED = "vulkan_driver", PENDING = "vulkan_starting", DEVICE = "vulkan_device";
    private static boolean initialized;
    private static volatile String activeName;

    static String activeName() { return activeName; }

    static File root(Context c) { return new File(c.getNoBackupFilesDir(), "vulkan"); }
    static SharedPreferences config(Context c) { return c.getSharedPreferences("drivers", Context.MODE_PRIVATE); }

    static void select(Context context, String id) {
        config(context).edit().putString(SELECTED, id).remove(PENDING).remove(DEVICE).apply();
    }

    private static native String load(String cache, String hooks, String directory, String name);
    private static native boolean ready();

    static synchronized void configure(Context context) {
        if (initialized) return;
        initialized = true;
        SharedPreferences prefs = config(context);
        String id = prefs.getString(SELECTED, "");
        if (id.isEmpty()) return;
        // A bad driver can terminate the process inside native code. Persist a safe
        // default before loading it. Only a real presentation restores the choice.
        if (!prefs.edit().remove(SELECTED).remove(DEVICE).putString(PENDING, id).commit()) return;
        try {
            DriverArchive driver = DriverArchive.verified(root(context), id, Build.VERSION.SDK_INT);
            String gpu = load(context.getCacheDir().getAbsolutePath(), context.getApplicationInfo().nativeLibraryDir,
                    driver.directory.getAbsolutePath(), driver.library);
            if (gpu == null) return;
            activeName = driver.name;
            Handler main = new Handler(Looper.getMainLooper());
            main.postDelayed(new Runnable() {
                @Override public void run() {
                    if (!id.equals(prefs.getString(PENDING, ""))) return;
                    if (!ready()) { main.postDelayed(this, 500); return; }
                    prefs.edit().remove(PENDING).putString(SELECTED, id).putString(DEVICE, gpu).apply();
                }
            }, 250);
        } catch (IOException | RuntimeException | LinkageError e) {
            Log.w("DuoVulkan", "System Vulkan fallback", e);
        }
    }
}
