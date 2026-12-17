package com.antonretro.multiverse;

import android.app.Activity;
import android.app.AlarmManager;
import android.app.PendingIntent;
import android.content.Context;
import android.content.Intent;
import android.graphics.Color;
import android.os.Build;
import android.os.Bundle;
import android.view.DisplayCutout;
import android.view.View;
import android.view.WindowInsets;
import android.view.WindowManager;

import org.libsdl.app.SDLActivity;

// SDL is linked statically into libmain.so (CMakeLists.txt, ANDROID), so only that library is loaded.
public class MultiverseActivity extends SDLActivity {
    @Override
    protected String[] getLibraries() {
        return new String[] { "main" };
    }

    // "Restart now" (N-14, engine/platform/Relaunch.cpp): Android 10+ blocks an activity start from an app that is no longer
    // shown, so only Android 7-9 (the MXQ-class TV boxes) restart themselves; newer ones keep "Restart the game to use it".
    public static boolean canRestart() {
        return Build.VERSION.SDK_INT < 29;
    }

    // Starts this app again 1.5 s from now (an exact alarm) (the game saves, quits cleanly, and its process exits in the meantime).
    public static boolean scheduleRestart(Activity a) {
        if (!canRestart() || a == null) return false;
        try {
            Intent i = a.getPackageManager().getLaunchIntentForPackage(a.getPackageName());
            if (i == null && Build.VERSION.SDK_INT >= 21) i = a.getPackageManager().getLeanbackLaunchIntentForPackage(a.getPackageName());
            if (i == null) return false;
            i.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_CLEAR_TASK);
            int flags = PendingIntent.FLAG_CANCEL_CURRENT;
            if (Build.VERSION.SDK_INT >= 23) flags |= PendingIntent.FLAG_IMMUTABLE;
            PendingIntent pi = PendingIntent.getActivity(a, 4142, i, flags);
            AlarmManager am = (AlarmManager) a.getSystemService(Context.ALARM_SERVICE);
            if (am == null) return false;
            // Exact (review): an inexact alarm may be batched and fire many seconds later on some boxes. 1.5 s leaves the
            // old process time to save and exit first.
            final long at = System.currentTimeMillis() + 1500;
            if (Build.VERSION.SDK_INT >= 19) am.setExact(AlarmManager.RTC, at, pi);
            else am.set(AlarmManager.RTC, at, pi);
            return true;
        } catch (Exception e) {
            return false;
        }
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        // Notches / punch holes (Beta 5): Android 15 (targetSdk 35) draws apps under the cutout. Pad the SDL view by the
        // cutout's safe insets, so the game's window (HUD, touch controls, menus) never sits under it; the strip stays black.
        if (Build.VERSION.SDK_INT >= 28 && mLayout != null) {
            mLayout.setBackgroundColor(Color.BLACK);
            mLayout.setOnApplyWindowInsetsListener(new View.OnApplyWindowInsetsListener() {
                @Override
                public WindowInsets onApplyWindowInsets(View v, WindowInsets insets) {
                    DisplayCutout c = insets.getDisplayCutout();
                    if (c != null) v.setPadding(c.getSafeInsetLeft(), c.getSafeInsetTop(), c.getSafeInsetRight(), c.getSafeInsetBottom());
                    else v.setPadding(0, 0, 0, 0);
                    return insets;
                }
            });
            mLayout.requestApplyInsets();
        }
    }
}
