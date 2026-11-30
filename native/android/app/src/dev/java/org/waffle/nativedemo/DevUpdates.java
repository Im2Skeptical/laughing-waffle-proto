package org.waffle.nativedemo;

import android.app.PendingIntent;
import android.content.Context;
import android.content.Intent;
import android.content.pm.PackageInstaller;
import android.os.Build;
import android.util.Log;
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
import java.util.Iterator;
import java.util.List;
import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

/**
 * Pulls builds that `phone.ps1 -Lane publish` put on the desktop. UI and art
 * files go into the same overlay and deploy record that phone.ps1 uses over
 * adb, so the two paths can be mixed. A code change installs the published APK.
 */
final class DevUpdates {
    static final String TAG = "WaffleDev";
    static final String[] LANES = {"code", "ui", "art"};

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
                if (have != null && sha.equals(have.optString(path)) && new File(overlay, path).isFile()) continue;
                downloads.add(new String[]{path, sha});
                total += sizes == null ? 0 : sizes.optLong(sha);
            }
            for (Iterator<String> it = have == null ? null : have.keys(); it != null && it.hasNext(); ) {
                String path = it.next();
                if (!want.has(path)) removals.add(path);
            }
        }
        JSONObject apk = manifest.optJSONObject("apk");
        boolean code = stale.contains("code") && apk != null;
        if (code) total += apk.optLong("size");

        long[] done = {0};
        File incoming = new File(overlay, ".incoming");
        ensureDirectory(incoming);
        for (String[] item : downloads) {
            String path = safePath(item[0]);
            progress.update("Downloading " + path, done[0], total);
            File temporary = new File(incoming, item[1]);
            download(item[1], temporary, done, total, progress);
            File target = new File(overlay, path);
            ensureDirectory(target.getParentFile());
            if (!temporary.renameTo(target)) throw new IOException("Could not place " + path);
        }
        for (String path : removals) {
            File target = new File(overlay, safePath(path));
            if (target.exists() && !target.delete()) Log.w(TAG, "Could not remove " + path);
        }
        incoming.delete();

        String now = Instant.now().toString();
        for (String lane : new String[]{"ui", "art"}) {
            if (!stale.contains(lane)) continue;
            JSONObject source = published.getJSONObject(lane);
            lanes.put(lane, new JSONObject().put("hash", source.getString("hash")).put("at", now)
                .put("files", source.getJSONObject("files")));
        }
        record.put("format", "waffle-phone-deploy").put("version", 1).put("lanes", lanes)
            .put("slot", manifest.optString("slot")).put("branch", manifest.optString("branch"))
            .put("revision", manifest.optString("revision")).put("appVersion", manifest.optString("appVersion"))
            .put("deployedAt", now).put("source", "in-app");
        saveRecord(record);

        if (!code) return null;
        File target = new File(context.getCacheDir(), "update.apk");
        progress.update("Downloading the app", done[0], total);
        download(apk.getString("sha"), target, done, total, progress);
        return target;
    }

    private void download(String sha, File out, long[] done, long total, Progress progress) throws IOException {
        HttpURLConnection connection = open("/v1/objects/" + sha);
        MessageDigest digest;
        try {
            digest = MessageDigest.getInstance("SHA-256");
        } catch (NoSuchAlgorithmException e) {
            throw new IOException(e);
        }
        long received = 0;
        long lastReport = 0;
        try (InputStream in = connection.getInputStream(); OutputStream file = new FileOutputStream(out)) {
            byte[] buffer = new byte[64 * 1024];
            for (int read; (read = in.read(buffer)) > 0; ) {
                file.write(buffer, 0, read);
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
            out.delete();
            throw new IOException("Checksum mismatch for " + sha.substring(0, 7) + " after " + received + " bytes");
        }
        shareFile(out);
    }

    /** Starts a self-update. The system shows a confirmation unless it is not required. */
    void install(File apk, Class<?> statusActivity) throws IOException {
        PackageInstaller installer = context.getPackageManager().getPackageInstaller();
        PackageInstaller.SessionParams params = new PackageInstaller.SessionParams(PackageInstaller.SessionParams.MODE_FULL_INSTALL);
        params.setAppPackageName(context.getPackageName());
        if (Build.VERSION.SDK_INT >= 31) params.setRequireUserAction(PackageInstaller.SessionParams.USER_ACTION_NOT_REQUIRED);
        params.setSize(apk.length());
        int id = installer.createSession(params);
        try (PackageInstaller.Session session = installer.openSession(id)) {
            try (InputStream in = new FileInputStream(apk); OutputStream out = session.openWrite("base.apk", 0, apk.length())) {
                byte[] buffer = new byte[256 * 1024];
                for (int read; (read = in.read(buffer)) > 0; ) out.write(buffer, 0, read);
                session.fsync(out);
            }
            Intent status = new Intent(context, statusActivity).setAction(DevUpdateActivity.ACTION_INSTALL_STATUS);
            PendingIntent pending = PendingIntent.getActivity(context, id, status,
                PendingIntent.FLAG_UPDATE_CURRENT | PendingIntent.FLAG_MUTABLE);
            session.commit(pending.getIntentSender());
        }
    }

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

    private static String toHex(byte[] bytes) {
        StringBuilder text = new StringBuilder(bytes.length * 2);
        for (byte b : bytes) text.append(String.format("%02x", b));
        return text.toString();
    }
}
