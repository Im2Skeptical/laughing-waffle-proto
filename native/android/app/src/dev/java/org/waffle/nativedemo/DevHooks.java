package org.waffle.nativedemo;

import android.app.Activity;
import android.content.Context;
import android.content.Intent;
import android.os.SystemClock;

/** Dev flavor: offers a desktop update when the game comes to the front. */
final class DevHooks {
    private static final long INTERVAL_MS = 30_000;
    private static long lastCheck = -INTERVAL_MS;

    private DevHooks() {}

    static void onResume(Activity activity) {
        long now = SystemClock.elapsedRealtime();
        if (now - lastCheck < INTERVAL_MS) return;
        lastCheck = now;
        Context app = activity.getApplicationContext();
        new Thread(() -> {
            DevUpdates updates = new DevUpdates(app);
            updates.syncInstalledCode();
            DevUpdates.Offer offer = updates.findOffer();
            if (offer == null || updates.isDismissed(offer)) return;
            activity.runOnUiThread(() -> {
                if (activity.isFinishing() || activity.isDestroyed()) return;
                activity.startActivity(new Intent(activity, DevUpdateActivity.class)
                    .putExtra(DevUpdateActivity.EXTRA_PROMPT, true));
            });
        }, "waffle-dev-check").start();
    }
}
