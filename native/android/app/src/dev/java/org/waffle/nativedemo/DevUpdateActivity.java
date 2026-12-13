package org.waffle.nativedemo;

import android.app.Activity;
import android.app.ActivityManager;
import android.content.Intent;
import android.content.pm.PackageInfo;
import android.content.pm.PackageInstaller;
import android.content.res.ColorStateList;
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
import android.util.TypedValue;
import android.view.Gravity;
import android.view.View;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ProgressBar;
import android.widget.ScrollView;
import android.widget.TextView;
import java.io.File;
import java.time.Instant;
import java.util.ArrayList;
import java.util.Comparator;
import java.util.List;
import java.util.concurrent.TimeUnit;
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
        reset("Update from the desktop", DevUpdates.buildTitle(slot) + "\nChanged: " + String.join(", ", stale)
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
        reset("Playing in Dev: " + updates.currentBuildTitle(slots), "Laughing Waffle: " + playerVersion());
        list.setVisibility(View.VISIBLE);
        if (slots.isEmpty()) {
            listItems.addView(reading("The desktop has no published builds. Run phone.ps1 -Lane publish there.", 14, true));
        } else {
            List<JSONObject> ordered = new ArrayList<>(slots);
            ordered.sort(Comparator.comparing((JSONObject slot) -> !slot.optString("slot").equals(current))
                .thenComparing(Comparator.comparingLong(DevUpdateActivity::publishedMillis).reversed()));
            long cutoff = System.currentTimeMillis() - TimeUnit.DAYS.toMillis(14);
            List<JSONObject> older = new ArrayList<>();
            for (JSONObject slot : ordered) {
                boolean here = slot.optString("slot").equals(current);
                if (here || publishedMillis(slot) >= cutoff) addBuild(slot, here);
                else older.add(slot);
            }
            if (!older.isEmpty()) {
                Button showOlder = actionButton("Show " + older.size() + " older builds", false, () -> {
                    listItems.removeViewAt(listItems.getChildCount() - 1);
                    for (JSONObject slot : older) addBuild(slot, false);
                });
                listItems.addView(showOlder);
            }
        }
        if (updates.playerInfo() != null) addAction("Open Laughing Waffle", false, this::openPlayer);
        addAction("Close", false, this::finish);
    }

    private void addBuild(JSONObject slot, boolean here) {
        String name = slot.optString("slot");
        LinearLayout row = new LinearLayout(this);
        row.setOrientation(LinearLayout.VERTICAL);
        row.setPadding(dp(12), dp(8), dp(12), dp(3));
        if (here) row.setBackgroundColor(0x3459a984);
        LinearLayout.LayoutParams spacing = new LinearLayout.LayoutParams(-1, -2);
        spacing.bottomMargin = dp(4);
        listItems.addView(row, spacing);

        TextView label = reading(DevUpdates.buildTitle(slot), 18, false);
        label.setTypeface(Typeface.DEFAULT_BOLD);
        label.setAccessibilityHeading(true);
        row.addView(label);
        String note = slot.optString("note");
        if (!note.trim().isEmpty()) row.addView(reading(note, 14, false));
        row.addView(reading(describe(slot), 12, true));

        LinearLayout buttons = new LinearLayout(this);
        buttons.setOrientation(getResources().getConfiguration().screenWidthDp < 455
            ? LinearLayout.VERTICAL : LinearLayout.HORIZONTAL);
        row.addView(buttons);
        List<String> stale = here ? updates.staleLanes(slot) : List.of();
        Button dev = actionButton(!here ? "Play in Dev" : stale.isEmpty()
            ? "Playing" : "Update (" + String.join(", ", stale) + ")", true, () -> confirmAndApply(name));
        dev.setEnabled(!here || !stale.isEmpty());
        buttons.addView(dev);

        String player = updates.playerState(slot, playerSha);
        if ("older".equals(player)) {
            TextView older = reading("Laughing Waffle: older than installed", 12, true);
            older.setPadding(dp(10), dp(4), 0, dp(4));
            older.setEnabled(false);
            buttons.addView(older);
        } else if ("install".equals(player) || "update".equals(player)) {
            buttons.addView(actionButton("install".equals(player) ? "Install as Laughing Waffle"
                : "Update Laughing Waffle", false, () -> installPlayer(name)));
        }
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

    private static long publishedMillis(JSONObject slot) {
        try {
            return Instant.parse(slot.optString("publishedAt")).toEpochMilli();
        } catch (RuntimeException ignored) {
            return 0;
        }
    }

    private static String describe(JSONObject slot) {
        List<String> parts = new ArrayList<>();
        parts.add(slot.optString("branch", slot.optString("slot")));
        String revision = slot.optString("revision");
        String commit = revision.replaceFirst("\\+dirty$", "");
        if (!commit.isEmpty()) parts.add(commit.substring(0, Math.min(8, commit.length())));
        if (slot.optBoolean("dirty") || revision.endsWith("+dirty")) parts.add("uncommitted");
        String version = slot.optString("appVersion");
        if (!version.isEmpty()) parts.add("v" + version);
        long when = publishedMillis(slot);
        if (when != 0) parts.add(DateUtils.getRelativeTimeSpanString(when, System.currentTimeMillis(),
            DateUtils.MINUTE_IN_MILLIS).toString());
        return String.join(" · ", parts);
    }

    private TextView reading(String text, int size, boolean muted) {
        TextView view = new TextView(this);
        view.setText(text);
        view.setTextSize(size);
        if (muted) {
            TypedValue value = new TypedValue();
            if (getTheme().resolveAttribute(android.R.attr.textColorSecondary, value, true)) {
                view.setTextColor(value.resourceId == 0 ? ColorStateList.valueOf(value.data) : getColorStateList(value.resourceId));
            }
        }
        return view;
    }

    private void buildViews() {
        int pad = dp(16);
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
        list.setFillViewport(true);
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
        setContentView(root);
        // Leave room for the dialog's margins and the display cutout.
        int width = Math.min(dp(620), getResources().getDisplayMetrics().widthPixels - dp(48));
        getWindow().setLayout(width, LinearLayout.LayoutParams.WRAP_CONTENT);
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
        actions.addView(actionButton(label, primary, action));
    }

    private Button actionButton(String label, boolean primary, Runnable action) {
        Button button = new Button(this, null, primary ? android.R.attr.buttonStyle : android.R.attr.borderlessButtonStyle);
        button.setAllCaps(false);
        button.setText(label);
        button.setOnClickListener(v -> action.run());
        return button;
    }

    private int dp(int value) {
        return Math.round(value * getResources().getDisplayMetrics().density);
    }
}
