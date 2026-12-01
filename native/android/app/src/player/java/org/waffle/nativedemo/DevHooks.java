package org.waffle.nativedemo;

import android.app.Activity;

/** Player flavor: no desktop updates. The dev flavor has the real hooks. */
final class DevHooks {
    private DevHooks() {}

    static void onResume(Activity activity) {}
}
