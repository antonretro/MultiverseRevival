package com.antonretro.multiverse;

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

    // A .mvrpack opened with the game (PackFileBridge): cold start passes the cached copy as main()'s argument, so it is
    // installed before the packs mount. Runs on SDL's thread (SDLMain), so the copy never blocks the UI thread.
    @Override
    protected String[] getArguments() {
        Intent i = getIntent();
        android.net.Uri uri = PackFileBridge.uriOf(i);
        if (uri == null) return super.getArguments();
        if (i != null) i.setAction(Intent.ACTION_MAIN);  // a recreated activity does not install it twice
        String path = PackFileBridge.copyToCache(this, uri);
        return path != null ? new String[] { path } : super.getArguments();
    }

    // Already running (singleInstance): queue it; the game polls PackFileBridge.takeIncomingPack().
    @Override
    protected void onNewIntent(Intent intent) {
        super.onNewIntent(intent);
        PackFileBridge.enqueue(PackFileBridge.uriOf(intent));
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
