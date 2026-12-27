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

    // A TV box (N-8 leftovers, engine/platform/Window.cpp): SDL_IsAndroidTV() only looks at the TV UI mode, and cheap boxes
    // run in the normal mode, so their remote turned every hint back into keyboard words. The MXQ Pro (Android 7.1) hides every
    // TV sign: UI mode normal, no leanback / television feature, and it CLAIMS a touchscreen feature it does not have. So also
    // a box: the leanback or television feature, or no input device that is a real touch screen (a phone or tablet always has
    // one; the box has only its remote, "aml_keypad"). ro.build.characteristics ("mbx", "tv") is read on the native side.
    public static boolean isTvDevice(Activity a) {
        if (a == null) return false;
        try {
            android.app.UiModeManager ui = (android.app.UiModeManager) a.getSystemService(Context.UI_MODE_SERVICE);
            if (ui != null && ui.getCurrentModeType() == android.content.res.Configuration.UI_MODE_TYPE_TELEVISION) return true;
            android.content.pm.PackageManager pm = a.getPackageManager();
            if (pm.hasSystemFeature("android.software.leanback") || pm.hasSystemFeature("android.hardware.type.television")) return true;
            for (int id : android.view.InputDevice.getDeviceIds()) {
                android.view.InputDevice d = android.view.InputDevice.getDevice(id);
                if (d == null || d.isVirtual()) continue;
                final int s = d.getSources();
                if ((s & android.view.InputDevice.SOURCE_TOUCHSCREEN) == android.view.InputDevice.SOURCE_TOUCHSCREEN)
                    return false;  // a real touch screen: a phone / tablet
                // Review: a mouse or touchpad and no touch screen is a touchless laptop (ChromeOS) or a mouse-driven stick, not
                // a remote box: no locked pad hints there. (The MXQ with its USB mouse is caught by "mbx" on the native side.)
                if ((s & android.view.InputDevice.SOURCE_MOUSE) == android.view.InputDevice.SOURCE_MOUSE ||
                    (s & android.view.InputDevice.SOURCE_TOUCHPAD) == android.view.InputDevice.SOURCE_TOUCHPAD)
                    return false;
            }
            return true;  // nothing to touch or point with: a box driven by a remote / pad
        } catch (Exception e) {
            return false;
        }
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

    // Hosting a LAN room (engine/platform/Relaunch.cpp, lanHosting): without this lock many phones drop the "is a game open?"
    // broadcast of the other devices. Held only while the room is open.
    private static android.net.wifi.WifiManager.MulticastLock lanLock;

    public static boolean lanHostStart(Activity a) {
        try {
            if (lanLock == null) {
                android.net.wifi.WifiManager w = (android.net.wifi.WifiManager)
                    a.getApplicationContext().getSystemService(Context.WIFI_SERVICE);
                if (w == null) return false;
                lanLock = w.createMulticastLock("mvr-lan");
                lanLock.setReferenceCounted(false);
            }
            lanLock.acquire();
            return true;
        } catch (Exception e) {
            return false;
        }
    }

    public static boolean lanHostStop(Activity a) {
        try {
            if (lanLock != null && lanLock.isHeld()) lanLock.release();
            return true;
        } catch (Exception e) {
            return false;
        }
    }

    // The file picker of the Import buttons (FilePickBridge.java).
    @Override
    protected void onActivityResult(int request, int code, Intent data) {
        if (request == FilePickBridge.REQUEST) FilePickBridge.onResult(this, code, data);
        else super.onActivityResult(request, code, data);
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
