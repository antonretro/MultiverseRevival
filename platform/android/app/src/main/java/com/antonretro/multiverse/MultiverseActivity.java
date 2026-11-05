package com.antonretro.multiverse;

import android.os.Bundle;
import android.view.WindowManager;

import org.libsdl.app.SDLActivity;

// SDL is linked statically into libmain.so (CMakeLists.txt, ANDROID), so only that library is loaded.
public class MultiverseActivity extends SDLActivity {
    @Override
    protected String[] getLibraries() {
        return new String[] { "main" };
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
    }
}
