package org.waffle.nativedemo;

import android.content.Context;
import android.graphics.Insets;
import android.os.Build;
import android.view.View;
import android.view.WindowInsets;
import org.libsdl.app.SDLActivity;
import org.libsdl.app.SDLSurface;

/**
 * Reports only the display cutout to SDL_GetWindowSafeArea. SDL also counts
 * system bars and gesture edges, which inset this fullscreen landscape game on
 * every side although nothing is drawn over it there.
 */
public class WaffleSurface extends SDLSurface {
    public WaffleSurface(Context context) {
        super(context);
    }

    @Override
    public WindowInsets onApplyWindowInsets(View v, WindowInsets insets) {
        WindowInsets result = super.onApplyWindowInsets(v, insets);
        if (Build.VERSION.SDK_INT >= 30 /* Android 11 (R) */) {
            Insets cutout = insets.getInsets(WindowInsets.Type.displayCutout());
            SDLActivity.onNativeInsetsChanged(cutout.left, cutout.right, cutout.top, cutout.bottom);
        }
        return result;
    }
}
