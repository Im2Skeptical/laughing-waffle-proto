package org.waffle.nativedemo;

import android.app.Activity;
import android.app.ActivityManager;
import android.content.Intent;
import android.content.pm.PackageInfo;
import android.content.pm.PackageInstaller;
import android.graphics.Typeface;
import android.net.Uri;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.os.Process;
import android.os.SystemClock;
import android.provider.Settings;
import android.text.format.DateUtils;
import android.util.Log;
import android.view.Gravity;
import android.view.View;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ProgressBar;
import android.widget.ScrollView;
import android.widget.TextView;
import java.io.File;
import java.time.Instant;
import java.util.List;
import java.util.Locale;
import org.json.JSONObject;

/**
 * Desktop build picker and updater. Runs in its own process (":updater") so it
 * can restart the game after replacing UI or art files.
 *
 * Opened by the game when the current slot has changed (EXTRA_PROMPT), or from
 * the launcher shortcut "Builds" to switch to another branch's build or to
 * install that build's player app (Laughing Waffle).
 */
public class DevUpdateActivity extends Activity {
    static final String EXTRA_PROMPT = "org.waffle.nativedemo.PROMPT";
    static final String ACTION_INSTALL_STATUS = "org.waffle.nativedemo.INSTALL_STATUS";
    static final String EXTRA_PACKAGE = "org.waffle.nativedemo.PACKAGE";
    static final String EXTRA_TOKEN = "org.waffle.nativedemo.INSTALL_TOKEN";

    private final Handler main = new Handler(Looper.getMainLooper());
    private DevUpdates updates;
    private LinearLayout root;
    private TextView title;
    private TextView body;
    private ProgressBar progress;
    private LinearLayout actions;
    private ScrollView list;
    private LinearLayout listItems;
    private File pendingApk;
    private String pendingPackage;
    private String playerSha = "";

    @Override
    protected void onCreate(Bundle saved) {
        super.onCreate(saved);
        setFinishOnTouchOutside(false);
        updates = new DevUpdates(this);
        buildViews();
        if (ACTION_INSTALL_STATUS.equals(getIntent().getAction())) {
            onInstallStatus(getIntent());
        } else {
            load(getIntent().getBooleanExtra(EXTRA_PROMPT, false));
        }
    }

    @Override
    protected void onNewIntent(Intent intent) {
        super.onNewIntent(intent);
        setIntent(intent);
        if (ACTION_INSTALL_STATUS.equals(intent.getAction())) onInstallStatus(intent);
        // A new prompt or the Builds shortcut reaching an open screen: refresh
        // it, unless a download or install is under way.
        else if (pendingApk == null && progress.getVisibility() != View.VISIBLE) {
            load(intent.getBooleanExtra(EXTRA_PROMPT, false));
        }
    }

    @Override
    protected void onResume() {
        super.onResume();
        // Back from "Install unknown apps" settings.
        if (pendingApk != null && getPackageManager().canRequestPackageInstalls()) {
            File apk = pendingApk;
            pendingApk = null;
            install(apk, pendingPackage);
        }
    }

    // ---- Screens -------------------------------------------------------------

    private void load(boolean prompt) {
        showBusy("Desktop builds", "Contacting the desktop...");
        background(() -> {
            List<JSONObject> slots = updates.slots();
            playerSha = updates.playerSha();
            String current = updates.currentSlot();
            JSONObject mine = null;
            for (JSONObject slot : slots) if (slot.optString("slot").equals(current)) mine = slot;
            final JSONObject offered = mine;
            main.post(() -> {
                boolean stale = offered != null && !updates.staleLanes(offered).isEmpty();
                // Android re-creates this screen with its prompt intent after a
                // self-update; by then there is nothing left to offer.
                if (prompt && !stale) finish();
                else if (prompt) showOffer(offered, slots);
                else showPicker(slots);
            });
        });
    }

    private void showOffer(JSONObject slot, List<JSONObject> slots) {
        List<String> stale = updates.staleLanes(slot);
        reset("Update from the desktop", describe(slot) + "\nChanged: " + String.join(", ", stale)
            + (stale.contains("code") ? "\nCode changes reinstall Laughing Waffle Dev. It restarts when that finishes." : ""));
        addAction("Update", true, () -> confirmAndApply(slot.optString("slot")));
        addAction("Not now", false, () -> {
            updates.dismiss(new DevUpdates.Offer(slot, stale));
            finish();
        });
        if (slots.size() > 1) addAction("Other builds", false, () -> showPicker(slots));
    }

    private void showPicker(List<JSONObject> slots) {
        String current = updates.currentSlot();
        reset("Desktop builds", slots.isEmpty()
            ? "The desktop has no published builds. Run phone.ps1 -Lane publish there."
            : "Dev app: " + (current.isEmpty() ? "unknown" : current) + ". Laughing Waffle: "
                + playerVersion() + ".");
        list.setVisibility(View.VISIBLE);
        for (JSONObject slot : slots) {
            List<String> stale = updates.staleLanes(slot);
            boolean here = slot.optString("slot").equals(current);
            TextView label = new TextView(this);
            label.setTextSize(15);
            label.setPadding(0, dp(10), 0, dp(2));
            label.setText((here ? "\u2022 " : "") + describe(slot));
            listItems.addView(label);
            LinearLayout row = new LinearLayout(this);
            Button dev = new Button(this);
            dev.setAllCaps(false);
            dev.setText(stale.isEmpty() ? "Dev: loaded" : "Load in Dev (" + String.join(", ", stale) + ")");
            dev.setEnabled(!stale.isEmpty());
            dev.setOnClickListener(v -> confirmAndApply(slot.optString("slot")));
            row.addView(dev);
            String state = updates.playerState(slot, playerSha);
            Button player = new Button(this);
            player.setAllCaps(false);
            player.setText(state == null ? "No Laughing Waffle APK"
                : state.equals("installed") ? "Laughing Waffle: installed"
                : state.equals("older") ? "Laughing Waffle: older than installed"
                : state.equals("install") ? "Install Laughing Waffle" : "Update Laughing Waffle");
            player.setEnabled("install".equals(state) || "update".equals(state));
            player.setOnClickListener(v -> installPlayer(slot.optString("slot")));
            row.addView(player);
            listItems.addView(row);
        }
        if (updates.playerInfo() != null) addAction("Open Laughing Waffle", false, this::openPlayer);
        addAction("Close", false, this::finish);
    }

    private String playerVersion() {
        PackageInfo info = updates.playerInfo();
        return info == null ? "not installed" : "v" + info.versionName;
    }

    private void confirmAndApply(String slotName) {
        showBusy("Updating", "Reading " + slotName + "...");
        background(() -> {
            JSONObject manifest = updates.manifest(slotName);
            File apk = updates.apply(manifest, (text, done, total) -> main.post(() -> {
                if (text != null) body.setText(text);
                progress.setIndeterminate(total <= 0);
                if (total > 0) progress.setProgress((int) (1000 * done / total));
            }));
            main.post(() -> {
                if (apk == null) restartGame();
                else install(apk, getPackageName());
            });
        });
    }

    /** Rebuilds the slot's player APK from local pieces plus downloads, then installs it. */
    private void installPlayer(String slotName) {
        showBusy("Laughing Waffle", "Reading " + slotName + "...");
        background(() -> {
            JSONObject manifest = updates.manifest(slotName);
            File apk = updates.buildPlayer(manifest, (text, done, total) -> main.post(() -> {
                if (text != null) body.setText(text);
                progress.setIndeterminate(total <= 0);
                if (total > 0) progress.setProgress((int) (1000 * done / total));
            }));
            main.post(() -> install(apk, DevUpdates.PLAYER));
        });
    }

    private void openPlayer() {
        Intent launch = getPackageManager().getLaunchIntentForPackage(DevUpdates.PLAYER);
        if (launch != null) startActivity(launch.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK));
        finish();
    }

    private void install(File apk, String packageName) {
        if (!getPackageManager().canRequestPackageInstalls()) {
            pendingApk = apk;
            pendingPackage = packageName;
            reset("Allow app updates", "Android needs permission once for Laughing Waffle Dev to install builds. "
                + "Turn on \"Allow from this source\", then come back.");
            addAction("Open settings", true, () -> startActivity(new Intent(Settings.ACTION_MANAGE_UNKNOWN_APP_SOURCES,
                Uri.parse("package:" + getPackageName()))));
            addAction("Cancel", false, this::finish);
            return;
        }
        boolean self = packageName.equals(getPackageName());
        showBusy("Installing", self ? "Laughing Waffle Dev restarts when the install finishes."
            : "Confirm the install when Android asks.");
        background(() -> updates.install(apk, packageName, DevUpdateActivity.class));
    }

    @SuppressWarnings("deprecation") // The typed getParcelableExtra needs API 33; this app runs on 31+.
    private void onInstallStatus(Intent intent) {
        // This activity is exported; ignore results that no install of ours sent.
        if (!updates.isInstallCallback(intent.getStringExtra(EXTRA_TOKEN))) {
            Log.w(DevUpdates.TAG, "Ignoring an install result without this app's token");
            load(false);
            return;
        }
        int status = intent.getIntExtra(PackageInstaller.EXTRA_STATUS, PackageInstaller.STATUS_FAILURE);
        if (status == PackageInstaller.STATUS_PENDING_USER_ACTION) {
            Intent confirm = intent.getParcelableExtra(Intent.EXTRA_INTENT);
            if (confirm != null) startActivity(confirm.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK));
            return;
        }
        if (status == PackageInstaller.STATUS_SUCCESS) {
            if (DevUpdates.PLAYER.equals(intent.getStringExtra(EXTRA_PACKAGE))) {
                reset("Laughing Waffle installed", "Laughing Waffle is now " + playerVersion() + ".");
                addAction("Open Laughing Waffle", true, this::openPlayer);
                addAction("Close", false, this::finish);
            } else {
                restartGame();
            }
            return;
        }
        showError("Install failed: " + intent.getStringExtra(PackageInstaller.EXTRA_STATUS_MESSAGE), null);
    }

    /** The game reads UI and art at start-up, so replace its process. */
    private void restartGame() {
        showBusy("Restarting", "Starting the updated game...");
        background(() -> {
            ActivityManager manager = getSystemService(ActivityManager.class);
            String game = getPackageName();
            for (ActivityManager.RunningAppProcessInfo info : manager.getRunningAppProcesses()) {
                if (game.equals(info.processName)) Process.killProcess(info.pid);
            }
            long deadline = SystemClock.elapsedRealtime() + 3000;
            while (SystemClock.elapsedRealtime() < deadline && gameRunning(manager, game)) SystemClock.sleep(50);
            main.post(() -> {
                startActivity(new Intent(this, DevWaffleActivity.class)
                    .addFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_CLEAR_TASK));
                finish();
            });
        });
    }

    private static boolean gameRunning(ActivityManager manager, String game) {
        List<ActivityManager.RunningAppProcessInfo> processes = manager.getRunningAppProcesses();
        if (processes != null) for (ActivityManager.RunningAppProcessInfo info : processes) {
            if (game.equals(info.processName)) return true;
        }
        return false;
    }

    // ---- View helpers -------------------------------------------------------

    private interface Work {
        void run() throws Exception;
    }

    private void background(Work work) {
        new Thread(() -> {
            try {
                work.run();
            } catch (Exception e) {
                Log.w(DevUpdates.TAG, "Desktop update failed", e);
                String where = updates.server() == null ? "" : " (" + updates.server() + ")";
                main.post(() -> showError(e.getMessage() + where, () -> load(false)));
            }
        }, "waffle-dev-update").start();
    }

    private String describe(JSONObject slot) {
        String when = "";
        try {
            long millis = Instant.parse(slot.optString("publishedAt")).toEpochMilli();
            when = " · " + DateUtils.getRelativeTimeSpanString(millis, System.currentTimeMillis(), DateUtils.MINUTE_IN_MILLIS);
        } catch (RuntimeException ignored) {
            // Older or hand-written slots may not carry a time.
        }
        String name = slot.optString("slot");
        String branch = slot.optString("branch", name);
        // Slots default to the branch; name a custom slot (-Slot) explicitly.
        String label = branch.replaceAll("[^A-Za-z0-9._-]", "-").equals(name) ? branch : name + " (" + branch + ")";
        return String.format(Locale.ROOT, "%s · %s · v%s%s", label,
            slot.optString("revision"), slot.optString("appVersion"), when);
    }

    private void buildViews() {
        int pad = dp(20);
        root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        root.setPadding(pad, pad, pad, dp(12));
        title = new TextView(this);
        title.setTextSize(20);
        title.setTypeface(Typeface.DEFAULT_BOLD);
        body = new TextView(this);
        body.setTextSize(15);
        body.setPadding(0, dp(8), 0, dp(8));
        progress = new ProgressBar(this, null, android.R.attr.progressBarStyleHorizontal);
        progress.setMax(1000);
        list = new ScrollView(this);
        listItems = new LinearLayout(this);
        listItems.setOrientation(LinearLayout.VERTICAL);
        list.addView(listItems);
        actions = new LinearLayout(this);
        actions.setGravity(Gravity.END);
        root.addView(title);
        root.addView(body);
        root.addView(progress, new LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT, dp(16)));
        root.addView(list, new LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT, 0, 1));
        root.addView(actions, new LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT,
            LinearLayout.LayoutParams.WRAP_CONTENT));
        // 560 dp, narrower in portrait so the buttons stay on screen.
        int width = Math.min(dp(560), getResources().getDisplayMetrics().widthPixels - dp(24));
        setContentView(root, new android.view.ViewGroup.LayoutParams(width, android.view.ViewGroup.LayoutParams.WRAP_CONTENT));
    }

    private void reset(String heading, String text) {
        title.setText(heading);
        body.setText(text);
        progress.setVisibility(View.GONE);
        list.setVisibility(View.GONE);
        listItems.removeAllViews();
        actions.removeAllViews();
    }

    private void showBusy(String heading, String text) {
        reset(heading, text);
        progress.setVisibility(View.VISIBLE);
        progress.setIndeterminate(true);
    }

    private void showError(String message, Runnable retry) {
        reset("Desktop update failed", message);
        if (retry != null) addAction("Retry", true, retry);
        addAction("Close", false, this::finish);
    }

    private void addAction(String label, boolean primary, Runnable action) {
        Button button = new Button(this, null, primary ? android.R.attr.buttonStyle : android.R.attr.borderlessButtonStyle);
        button.setAllCaps(false);
        button.setText(label);
        button.setOnClickListener(v -> action.run());
        actions.addView(button);
    }

    private int dp(int value) {
        return Math.round(value * getResources().getDisplayMetrics().density);
    }
}
