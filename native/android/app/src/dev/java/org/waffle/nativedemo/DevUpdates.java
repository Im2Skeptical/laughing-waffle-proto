package org.waffle.nativedemo;

import android.app.PendingIntent;
import android.content.Context;
import android.content.Intent;
import android.content.pm.PackageInfo;
import android.content.pm.PackageInstaller;
import android.content.pm.PackageManager;
import android.content.pm.Signature;
import android.os.Build;
import android.util.Log;
import java.io.BufferedOutputStream;
import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.net.URLEncoder;
import java.nio.charset.StandardCharsets;
import java.security.MessageDigest;
import java.security.NoSuchAlgorithmException;
import java.time.Instant;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Iterator;
import java.util.List;
import java.util.Locale;
import java.util.UUID;
import java.util.regex.Pattern;
import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

/**
 * Pulls builds that `phone.ps1 -Lane publish` put on the desktop. UI and art
 * files go into the same overlay and deploy record that phone.ps1 uses over
 * adb, so the two paths can be mixed. A code change installs the published APK,
 * and the player app (Laughing Waffle) installs from the same slot. APKs are
 * rebuilt from pieces already on the phone where possible (DevApks).
 */
final class DevUpdates {
    static final String TAG = "WaffleDev";
    static final String[] LANES = {"code", "ui", "art"};
    static final String PLAYER = "org.waffle.nativedemo";
    private static final Pattern SHA = Pattern.compile("[0-9a-f]{64}");
    /** One overlay or APK build at a time, even if Builds is reopened mid-download. */
    private static final Object WORK = new Object();

    interface Progress {
        void update(String text, long done, long total);
    }

    /** A published slot and what it would change on this phone. */
    static final class Offer {
        final JSONObject slot;
        final List<String> lanes;

        Offer(JSONObject slot, List<String> lanes) {
            this.slot = slot;
            this.lanes = lanes;
        }

        String name() { return slot.optString("slot"); }

        String identity() {
            StringBuilder text = new StringBuilder(name());
            JSONObject lanes = slot.optJSONObject("lanes");
            for (String lane : LANES) text.append(':').append(lanes == null ? "" : hash(lanes, lane));
            return text.toString();
        }
    }

    private final Context context;
    private final JSONObject config;
    final File overlay;
    private String workingUrl;

    DevUpdates(Context context) {
        this.context = context.getApplicationContext();
        this.config = readConfig();
        File external = this.context.getExternalFilesDir(null);
        this.overlay = new File(external, "overlay");
        // Try the address that last answered first, so a phone without
        // Tailscale at home does not wait out the tailnet address every time.
        try {
            String remembered = new String(readAll(new FileInputStream(urlFile())), StandardCharsets.UTF_8).trim();
            JSONArray urls = config.optJSONArray("urls");
            for (int i = 0; urls != null && i < urls.length(); i++) {
                if (urls.optString(i).equals(remembered)) workingUrl = remembered;
            }
        } catch (IOException ignored) {
            // First run, or the file was cleared.
        }
    }

    private File urlFile() { return new File(context.getFilesDir(), "dev-update-url.txt"); }

    private void rememberUrl(String url) {
        try (OutputStream out = new FileOutputStream(urlFile())) {
            out.write(url.getBytes(StandardCharsets.UTF_8));
        } catch (IOException e) {
            Log.w(TAG, "Could not remember " + url, e);
        }
    }

    boolean configured() { return config.optJSONArray("urls") != null && !config.optString("key").isEmpty(); }

    /** Code hash baked into the installed APK. */
    String installedCode() { return config.optString("codeHash"); }

    String currentSlot() { return record().optString("slot", config.optString("slot")); }

    String currentBuildTitle(List<JSONObject> slots) {
        String current = currentSlot();
        for (JSONObject slot : slots) {
            if (slot.optString("slot").equals(current)) return buildTitle(slot);
        }
        JSONObject loaded = record();
        if (!loaded.optString("slot").isEmpty()) return buildTitle(loaded);
        return buildTitle(config);
    }

    static String buildTitle(JSONObject slot) {
        String title = slot.optString("title");
        if (!title.trim().isEmpty()) return title;
        String branch = slot.optString("branch", slot.optString("slot"));
        if (branch.equals("main")) return "Main game";
        String name = branch.replaceFirst("^(?:(?:t3|proto)[/-])+", "")
            .replaceAll("[-_/]+", " ").trim().toLowerCase(Locale.ROOT);
        if (name.isEmpty()) return "Laughing Waffle";
        int first = Character.charCount(name.codePointAt(0));
        return name.substring(0, first).toUpperCase(Locale.ROOT) + name.substring(first);
    }

    // ---- Deploy record ---------------------------------------------------

    JSONObject record() {
        File file = new File(overlay, "deploy.json");
        try {
            return new JSONObject(new String(readAll(new FileInputStream(file)), StandardCharsets.UTF_8));
        } catch (IOException | JSONException e) {
            return new JSONObject();
        }
    }

    private void saveRecord(JSONObject record) throws IOException {
        ensureDirectory(overlay);
        File temporary = new File(overlay, "deploy.json.tmp");
        try (OutputStream out = new FileOutputStream(temporary)) {
            out.write(record.toString().getBytes(StandardCharsets.UTF_8));
        }
        shareFile(temporary);
        if (!temporary.renameTo(new File(overlay, "deploy.json"))) throw new IOException("Could not replace deploy.json");
    }

    /** After an in-app APK install, the record still names the old code. */
    void syncInstalledCode() {
        String code = installedCode();
        if (code.isEmpty()) return;
        try {
            JSONObject record = record();
            JSONObject lanes = record.optJSONObject("lanes");
            if (lanes == null) record.put("lanes", lanes = new JSONObject());
            if (code.equals(hash(lanes, "code"))) return;
            lanes.put("code", new JSONObject().put("hash", code).put("at", Instant.now().toString()));
            if (!record.has("format")) record.put("format", "waffle-phone-deploy").put("version", 1);
            saveRecord(record);
        } catch (IOException | JSONException e) {
            Log.w(TAG, "Could not update the deploy record", e);
        }
    }

    List<String> staleLanes(JSONObject slot) {
        List<String> stale = new ArrayList<>();
        JSONObject published = slot.optJSONObject("lanes");
        JSONObject mine = record().optJSONObject("lanes");
        if (published == null) return stale;
        for (String lane : LANES) {
            String have = lane.equals("code") ? installedCode() : mine == null ? "" : hash(mine, lane);
            if (!hash(published, lane).equals(have)) stale.add(lane);
        }
        return stale;
    }

    // ---- Dismissal (a file, because the game and updater are separate processes)

    boolean isDismissed(Offer offer) {
        try {
            return new String(readAll(new FileInputStream(dismissedFile())), StandardCharsets.UTF_8).equals(offer.identity());
        } catch (IOException e) {
            return false;
        }
    }

    void dismiss(Offer offer) {
        try (OutputStream out = new FileOutputStream(dismissedFile())) {
            out.write(offer.identity().getBytes(StandardCharsets.UTF_8));
        } catch (IOException e) {
            Log.w(TAG, "Could not record dismissal", e);
        }
    }

    private File dismissedFile() { return new File(context.getFilesDir(), "dev-update-dismissed.txt"); }

    // ---- Desktop -----------------------------------------------------------

    String server() { return workingUrl; }

    List<JSONObject> slots() throws IOException, JSONException {
        JSONArray array = new JSONObject(new String(get("/v1/slots"), StandardCharsets.UTF_8)).getJSONArray("slots");
        List<JSONObject> slots = new ArrayList<>();
        for (int i = 0; i < array.length(); i++) slots.add(array.getJSONObject(i));
        return slots;
    }

    JSONObject manifest(String slot) throws IOException, JSONException {
        return new JSONObject(new String(get("/v1/slots/" + URLEncoder.encode(slot, "UTF-8")), StandardCharsets.UTF_8));
    }

    /** The current slot if the desktop has something newer for it, else null. */
    Offer findOffer() {
        if (!configured()) return null;
        try {
            String current = currentSlot();
            for (JSONObject slot : slots()) {
                if (!slot.optString("slot").equals(current)) continue;
                List<String> stale = staleLanes(slot);
                Log.i(TAG, "Desktop " + workingUrl + " slot " + current + ": "
                    + (stale.isEmpty() ? "up to date" : "changed " + String.join(", ", stale)));
                return stale.isEmpty() ? null : new Offer(slot, stale);
            }
            Log.i(TAG, "Desktop " + workingUrl + " has no slot " + current);
        } catch (IOException | JSONException e) {
            Log.i(TAG, "No desktop update check: " + e.getMessage());
        }
        return null;
    }

    private byte[] get(String path) throws IOException {
        HttpURLConnection connection = open(path);
        try (InputStream in = connection.getInputStream()) {
            return readAll(in);
        } finally {
            connection.disconnect();
        }
    }

    /** Tries the desktop's Tailscale address, then its LAN address. */
    private HttpURLConnection open(String path) throws IOException {
        List<String> candidates = new ArrayList<>();
        if (workingUrl != null) candidates.add(workingUrl);
        JSONArray urls = config.optJSONArray("urls");
        for (int i = 0; urls != null && i < urls.length(); i++) {
            String url = urls.optString(i);
            if (!candidates.contains(url)) candidates.add(url);
        }
        IOException last = new IOException("No desktop address in dev/update.json");
        for (String base : candidates) {
            HttpURLConnection connection = null;
            try {
                connection = (HttpURLConnection) new URL(base + path).openConnection();
                connection.setConnectTimeout(2000);
                connection.setReadTimeout(30000);
                connection.setRequestProperty("X-Waffle-Key", config.optString("key"));
                int status = connection.getResponseCode();
                if (status != 200) throw new IOException(base + path + " answered HTTP " + status);
                if (!base.equals(workingUrl)) rememberUrl(base);
                workingUrl = base;
                return connection;
            } catch (IOException e) {
                if (connection != null) connection.disconnect();
                last = e;
                if (base.equals(workingUrl)) workingUrl = null;
            }
        }
        throw last;
    }

    // ---- Applying a slot ---------------------------------------------------

    /**
     * Downloads the slot's stale UI and art files into the overlay and, when
     * the code differs, its APK into the cache. Returns the APK to install, or
     * null when only the overlay changed.
     */
    File apply(JSONObject manifest, Progress progress) throws IOException, JSONException {
        synchronized (WORK) {
            return applyLocked(manifest, progress);
        }
    }

    private File applyLocked(JSONObject manifest, Progress progress) throws IOException, JSONException {
        List<String> stale = staleLanes(manifest);
        JSONObject published = manifest.getJSONObject("lanes");
        JSONObject sizes = manifest.optJSONObject("sizes");
        JSONObject record = record();
        JSONObject lanes = record.optJSONObject("lanes");
        if (lanes == null) lanes = new JSONObject();

        List<String[]> downloads = new ArrayList<>();
        List<String> removals = new ArrayList<>();
        long total = 0;
        for (String lane : new String[]{"ui", "art"}) {
            if (!stale.contains(lane)) continue;
            JSONObject want = published.getJSONObject(lane).getJSONObject("files");
            JSONObject mine = lanes.optJSONObject(lane);
            JSONObject have = mine == null ? null : mine.optJSONObject("files");
            for (Iterator<String> it = want.keys(); it.hasNext(); ) {
                String path = it.next();
                String sha = want.getString(path);
                if (have != null && sha.equals(have.optString(path)) && new File(overlay, safePath(path)).isFile()) continue;
                downloads.add(new String[]{safePath(path), checkSha(sha)});
                total += sizes == null ? 0 : sizes.optLong(sha);
            }
            for (Iterator<String> it = have == null ? null : have.keys(); it != null && it.hasNext(); ) {
                String path = it.next();
                if (!want.has(path)) removals.add(safePath(path));
            }
        }
        JSONObject apk = manifest.optJSONObject("apk");
        boolean code = stale.contains("code") && apk != null;

        // Download and check every file before touching the overlay.
        long[] done = {0};
        File incoming = new File(overlay, ".incoming");
        deleteTree(incoming);
        ensureDirectory(incoming);
        for (int i = 0; i < downloads.size(); i++) {
            String[] item = downloads.get(i);
            progress.update("Downloading " + item[0], done[0], total);
            download(item[1], new File(incoming, i + "-" + item[1]), done, total, progress);
        }

        // Until every file is placed, the record must not vouch for the overlay:
        // clear the lane hashes and drop the files about to change. A failure
        // below leaves those lanes stale, so the next update or adb push redoes them.
        String now = Instant.now().toString();
        if (!downloads.isEmpty() || !removals.isEmpty()) {
            for (String lane : new String[]{"ui", "art"}) {
                if (!stale.contains(lane)) continue;
                JSONObject mine = lanes.optJSONObject(lane);
                JSONObject files = mine == null ? null : mine.optJSONObject("files");
                files = files == null ? new JSONObject() : new JSONObject(files.toString());
                for (String[] item : downloads) files.remove(item[0]);
                for (String path : removals) files.remove(path);
                lanes.put(lane, new JSONObject().put("hash", "").put("at", now).put("files", files));
            }
            record.put("lanes", lanes);
            saveRecord(record);
        }
        for (int i = 0; i < downloads.size(); i++) {
            String[] item = downloads.get(i);
            File target = new File(overlay, item[0]);
            ensureDirectory(target.getParentFile());
            if (!new File(incoming, i + "-" + item[1]).renameTo(target)) throw new IOException("Could not place " + item[0]);
        }
        for (String path : removals) {
            File target = new File(overlay, path);
            if (target.exists() && !target.delete()) throw new IOException("Could not remove " + path);
        }
        deleteTree(incoming);

        for (String lane : new String[]{"ui", "art"}) {
            if (!stale.contains(lane)) continue;
            JSONObject source = published.getJSONObject(lane);
            lanes.put(lane, new JSONObject().put("hash", source.getString("hash")).put("at", now)
                .put("files", source.getJSONObject("files")));
        }
        record.put("format", "waffle-phone-deploy").put("version", 1).put("lanes", lanes)
            .put("slot", manifest.optString("slot")).put("branch", manifest.optString("branch"))
            .put("title", manifest.optString("title"))
            .put("revision", manifest.optString("revision")).put("appVersion", manifest.optString("appVersion"))
            .put("deployedAt", now).put("source", "in-app");
        saveRecord(record);

        if (!code) return null;
        return buildApk(apk, newApkFile("update"), "Laughing Waffle Dev", progress);
    }

    private void download(String sha, File out, long[] done, long total, Progress progress) throws IOException {
        checkSha(sha);
        try (OutputStream file = new FileOutputStream(out)) {
            fetch(sha, file, done, total, progress);
        } catch (IOException e) {
            out.delete();
            throw e;
        }
        shareFile(out);
    }

    private byte[] fetch(String sha, long[] done, long total, Progress progress) throws IOException {
        ByteArrayOutputStream bytes = new ByteArrayOutputStream();
        fetch(sha, bytes, done, total, progress);
        return bytes.toByteArray();
    }

    /** Streams object `sha` into `out` and checks its SHA-256. */
    private void fetch(String sha, OutputStream out, long[] done, long total, Progress progress) throws IOException {
        HttpURLConnection connection = open("/v1/objects/" + checkSha(sha));
        MessageDigest digest = sha256();
        long received = 0;
        long lastReport = done[0];
        try (InputStream in = connection.getInputStream()) {
            byte[] buffer = new byte[64 * 1024];
            for (int read; (read = in.read(buffer)) > 0; ) {
                out.write(buffer, 0, read);
                digest.update(buffer, 0, read);
                received += read;
                done[0] += read;
                if (done[0] - lastReport > 256 * 1024) {
                    lastReport = done[0];
                    progress.update(null, done[0], total);
                }
            }
        } finally {
            connection.disconnect();
        }
        if (!toHex(digest.digest()).equals(sha)) {
            throw new IOException("Checksum mismatch for " + sha.substring(0, 7) + " after " + received + " bytes");
        }
    }

    // ---- APKs ----------------------------------------------------------------

    /**
     * Writes the APK that a slot's apk or player entry describes to `out`. With
     * a recipe, pieces already on the phone are reused and only the rest is
     * downloaded. The result must match the published SHA-256 exactly.
     */
    File buildApk(JSONObject apk, File out, String label, Progress progress) throws IOException, JSONException {
        long[] done = {0};
        String recipeSha = apk.optString("recipe");
        if (recipeSha.isEmpty()) {
            progress.update("Downloading " + label, 0, apk.optLong("size"));
            download(apk.getString("sha"), out, done, apk.optLong("size"), progress);
            return out;
        }
        progress.update("Checking " + label + "...", 0, 0);
        JSONObject recipe = new JSONObject(new String(fetch(recipeSha, done, 0, progress), StandardCharsets.UTF_8));
        DevApks local = localSources();
        JSONArray parts = recipe.getJSONArray("parts");
        long total = recipe.getJSONObject("glue").getLong("size");
        for (int i = 0; i < parts.length(); i++) {
            JSONArray part = parts.getJSONArray(i);
            if (part.length() == 3 && !local.mayHave(part)) total += part.getLong(1);
        }
        done[0] = 0;
        progress.update(String.format(Locale.ROOT, "%s: downloading %.1f MB of %.1f MB",
            label, total / 1048576.0, recipe.getLong("size") / 1048576.0), 0, total);
        byte[] glue = fetch(recipe.getJSONObject("glue").getString("sha"), done, total, progress);
        MessageDigest whole = sha256();
        long written = 0;
        long reused = 0;
        int glueAt = 0;
        try (OutputStream file = new BufferedOutputStream(new FileOutputStream(out), 256 * 1024)) {
            for (int i = 0; i < parts.length(); i++) {
                JSONArray part = parts.getJSONArray(i);
                byte[] bytes;
                int offset = 0;
                int length;
                if (part.length() == 1) {
                    bytes = glue;
                    offset = glueAt;
                    length = part.getInt(0);
                    glueAt += length;
                } else {
                    bytes = null;
                    for (byte[] candidate : local.candidates(part)) {
                        if (toHex(sha256().digest(candidate)).equals(part.getString(0))) {
                            bytes = candidate;
                            break;
                        }
                    }
                    if (bytes != null) reused += bytes.length;
                    else bytes = fetch(part.getString(0), done, total, progress);
                    length = bytes.length;
                }
                file.write(bytes, offset, length);
                whole.update(bytes, offset, length);
                written += length;
            }
        } catch (IOException e) {
            out.delete();
            throw e;
        }
        if (written != recipe.getLong("size") || !toHex(whole.digest()).equals(recipe.getString("sha"))) {
            out.delete();
            throw new IOException("The rebuilt " + label + " APK does not match the published one");
        }
        Log.i(TAG, label + ": reused " + reused + " bytes, downloaded " + done[0]);
        return out;
    }

    private DevApks localSources() {
        DevApks local = new DevApks();
        local.addOverlay(overlay, record());
        local.addApk(context.getApplicationInfo().sourceDir);
        PackageInfo player = playerInfo();
        if (player != null) local.addApk(player.applicationInfo.sourceDir);
        return local;
    }

    // ---- Player app (Laughing Waffle) -----------------------------------------

    PackageInfo playerInfo() {
        try {
            return context.getPackageManager().getPackageInfo(PLAYER, 0);
        } catch (PackageManager.NameNotFoundException e) {
            return null;
        }
    }

    /** SHA-256 of the installed player APK, cached until it is reinstalled. */
    String playerSha() {
        PackageInfo info = playerInfo();
        if (info == null) return "";
        File apk = new File(info.applicationInfo.sourceDir);
        String key = apk.getPath() + "|" + info.lastUpdateTime + "|" + apk.length();
        File cache = new File(context.getFilesDir(), "player-apk-sha.txt");
        try {
            String[] cached = new String(readAll(new FileInputStream(cache)), StandardCharsets.UTF_8).split("\n");
            if (cached.length == 2 && cached[0].equals(key)) return cached[1];
        } catch (IOException ignored) {
            // Not hashed yet.
        }
        try (InputStream in = new FileInputStream(apk)) {
            MessageDigest digest = sha256();
            byte[] buffer = new byte[256 * 1024];
            for (int read; (read = in.read(buffer)) > 0; ) digest.update(buffer, 0, read);
            String sha = toHex(digest.digest());
            try (OutputStream out = new FileOutputStream(cache)) {
                out.write((key + "\n" + sha).getBytes(StandardCharsets.UTF_8));
            }
            return sha;
        } catch (IOException e) {
            Log.w(TAG, "Could not read the installed player APK", e);
            return "";
        }
    }

    /**
     * What installing a slot's player APK would do: "install", "update",
     * "installed" or "older" (Android cannot downgrade in place). Null when the
     * slot has no player APK.
     */
    String playerState(JSONObject slot, String installedSha) {
        JSONObject player = slot.optJSONObject("player");
        if (player == null) return null;
        PackageInfo info = playerInfo();
        if (info == null) return "install";
        if (player.optString("sha").equals(installedSha)) return "installed";
        if (player.optLong("versionCode") < info.getLongVersionCode()) return "older";
        return "update";
    }

    File buildPlayer(JSONObject manifest, Progress progress) throws IOException, JSONException {
        JSONObject player = manifest.optJSONObject("player");
        if (player == null) throw new IOException("This build has no Laughing Waffle APK. Publish it again.");
        PackageInfo info = playerInfo();
        if (info != null && player.optLong("versionCode") < info.getLongVersionCode()) {
            throw new IOException("Laughing Waffle on this phone is v" + info.versionName + ", newer than this build's v"
                + manifest.optString("appVersion") + ". Android cannot install an older version over it.");
        }
        synchronized (WORK) {
            return buildApk(player, newApkFile("player"), "Laughing Waffle", progress);
        }
    }

    /** A fresh file per build, so an install never reads bytes another build is writing. */
    private File newApkFile(String prefix) throws IOException {
        File cache = context.getCacheDir();
        long old = System.currentTimeMillis() - 24L * 3600 * 1000;
        File[] files = cache.listFiles((dir, name) -> name.endsWith(".apk"));
        if (files != null) for (File file : files) if (file.lastModified() < old) file.delete();
        return File.createTempFile(prefix + "-", ".apk", cache);
    }

    /**
     * Installs this app's update or the player app. Android asks the user to
     * confirm, and Play Protect may ask to scan it.
     */
    void install(File apk, String packageName, Class<?> statusActivity) throws IOException {
        checkApk(apk, packageName);
        PackageInstaller installer = context.getPackageManager().getPackageInstaller();
        PackageInstaller.SessionParams params = new PackageInstaller.SessionParams(PackageInstaller.SessionParams.MODE_FULL_INSTALL);
        params.setAppPackageName(packageName);
        if (Build.VERSION.SDK_INT >= 31) params.setRequireUserAction(PackageInstaller.SessionParams.USER_ACTION_NOT_REQUIRED);
        params.setSize(apk.length());
        int id = installer.createSession(params);
        try (PackageInstaller.Session session = installer.openSession(id)) {
            try (InputStream in = new FileInputStream(apk); OutputStream out = session.openWrite("base.apk", 0, apk.length())) {
                byte[] buffer = new byte[256 * 1024];
                for (int read; (read = in.read(buffer)) > 0; ) out.write(buffer, 0, read);
                session.fsync(out);
            }
            Intent status = new Intent(context, statusActivity).setAction(DevUpdateActivity.ACTION_INSTALL_STATUS)
                .putExtra(DevUpdateActivity.EXTRA_PACKAGE, packageName)
                .putExtra(DevUpdateActivity.EXTRA_TOKEN, newInstallToken());
            PendingIntent pending = PendingIntent.getActivity(context, id, status,
                PendingIntent.FLAG_UPDATE_CURRENT | PendingIntent.FLAG_MUTABLE);
            session.commit(pending.getIntentSender());
        }
    }

    /**
     * The APK must be the expected package, signed like this app (both use the
     * project debug key). Android checks the signer on an update, but not on a
     * first install of the player app.
     */
    private void checkApk(File apk, String packageName) throws IOException {
        PackageManager manager = context.getPackageManager();
        PackageInfo archive = manager.getPackageArchiveInfo(apk.getPath(), PackageManager.GET_SIGNING_CERTIFICATES);
        if (archive == null || !packageName.equals(archive.packageName)) {
            throw new IOException("The downloaded APK is not " + packageName);
        }
        try {
            PackageInfo self = manager.getPackageInfo(context.getPackageName(), PackageManager.GET_SIGNING_CERTIFICATES);
            Signature[] mine = self.signingInfo.getApkContentsSigners();
            if (archive.signingInfo == null || !Arrays.equals(archive.signingInfo.getApkContentsSigners(), mine)) {
                throw new IOException("The downloaded " + packageName + " APK is not signed with this app's key");
            }
        } catch (PackageManager.NameNotFoundException e) {
            throw new IOException(e);
        }
    }

    /**
     * Install results come back to an exported activity. Only a callback that
     * carries the token of this app's latest install session is trusted.
     */
    private String newInstallToken() throws IOException {
        String token = UUID.randomUUID().toString();
        try (OutputStream out = new FileOutputStream(tokenFile())) {
            out.write(token.getBytes(StandardCharsets.UTF_8));
        }
        return token;
    }

    boolean isInstallCallback(String token) {
        if (token == null || token.isEmpty()) return false;
        try {
            return token.equals(new String(readAll(new FileInputStream(tokenFile())), StandardCharsets.UTF_8));
        } catch (IOException e) {
            return false;
        }
    }

    private File tokenFile() { return new File(context.getFilesDir(), "install-token.txt"); }

    // ---- Helpers -----------------------------------------------------------

    private JSONObject readConfig() {
        try (InputStream in = context.getAssets().open("dev/update.json")) {
            return new JSONObject(new String(readAll(in), StandardCharsets.UTF_8));
        } catch (IOException | JSONException e) {
            Log.w(TAG, "No dev/update.json in this APK; desktop updates are off", e);
            return new JSONObject();
        }
    }

    static String hash(JSONObject lanes, String lane) {
        JSONObject value = lanes.optJSONObject(lane);
        return value == null ? "" : value.optString("hash");
    }

    /** Object ids are SHA-256 hex; anything else could name a path. */
    private static String checkSha(String sha) throws IOException {
        if (sha == null || !SHA.matcher(sha).matches()) throw new IOException("Refusing object id " + sha);
        return sha;
    }

    private static void deleteTree(File file) {
        File[] children = file.listFiles();
        if (children != null) for (File child : children) deleteTree(child);
        file.delete();
    }

    private static String safePath(String path) throws IOException {
        if (path.isEmpty() || path.startsWith("/") || path.contains("\\") || ("/" + path + "/").contains("/../")) {
            throw new IOException("Refusing path " + path);
        }
        return path;
    }

    /** adb (shell) and this app both write here; neither shares a group with the other. */
    private void ensureDirectory(File directory) throws IOException {
        List<File> created = new ArrayList<>();
        for (File d = directory; d != null && !d.exists(); d = d.getParentFile()) created.add(0, d);
        if (!directory.isDirectory() && !directory.mkdirs()) throw new IOException("Could not create " + directory);
        for (File d : created) {
            d.setReadable(true, false);
            d.setWritable(true, false);
            d.setExecutable(true, false);
        }
    }

    private static void shareFile(File file) {
        file.setReadable(true, false);
        file.setWritable(true, false);
    }

    private static byte[] readAll(InputStream in) throws IOException {
        try (InputStream input = in) {
            ByteArrayOutputStream out = new ByteArrayOutputStream();
            byte[] buffer = new byte[16 * 1024];
            for (int read; (read = input.read(buffer)) > 0; ) out.write(buffer, 0, read);
            return out.toByteArray();
        }
    }

    private static MessageDigest sha256() throws IOException {
        try {
            return MessageDigest.getInstance("SHA-256");
        } catch (NoSuchAlgorithmException e) {
            throw new IOException(e);
        }
    }

    private static String toHex(byte[] bytes) {
        StringBuilder text = new StringBuilder(bytes.length * 2);
        for (byte b : bytes) text.append(String.format("%02x", b));
        return text.toString();
    }
}
