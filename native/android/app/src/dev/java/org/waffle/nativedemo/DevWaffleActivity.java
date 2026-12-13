package org.waffle.nativedemo;

import android.content.Intent;
import android.net.Uri;
import android.os.Bundle;
import android.util.Log;
import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.net.HttpURLConnection;
import java.net.Proxy;
import java.net.URI;
import java.util.Set;
import java.util.concurrent.Future;
import java.util.concurrent.ScheduledThreadPoolExecutor;

/** Development-only transport. Case validation and opening belong to the native app. */
public final class DevWaffleActivity extends WaffleActivity {
    private static final int MAX_BYTES = 8 * 1024 * 1024;
    private static final String MIME = "application/vnd.waffle.case+json";
    private static final Set<String> STARTERS = Set.of("/seeded-opening", "/settlement", "/life-decision");
    private final ScheduledThreadPoolExecutor requests = new ScheduledThreadPoolExecutor(1);
    private Future<?> download;
    private int sequence;

    private static native void caseReady(byte[] bytes, String error, boolean fromLink);

    // Called by the game's title screen on SDL's thread.
    public void openBuilds() {
        runOnUiThread(() -> {
            if (!isFinishing() && !isDestroyed()) startActivity(new Intent(this, DevUpdateActivity.class));
        });
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        requests.setRemoveOnCancelPolicy(true);
        accept(getIntent());
    }

    @Override
    protected void onNewIntent(Intent intent) {
        super.onNewIntent(intent);
        setIntent(intent);
        accept(intent);
    }

    @Override
    protected void onDestroy() {
        ++sequence;
        requests.shutdownNow();
        super.onDestroy();
    }

    private void accept(Intent intent) {
        final Uri link = intent.getData();
        if (!Intent.ACTION_VIEW.equals(intent.getAction()) || link == null || !"waffle-dev".equals(link.getScheme())) return;
        final boolean fromLink = "case".equals(link.getHost());
        final int id = ++sequence;
        if (download != null) download.cancel(true);
        download = requests.submit(() -> {
            try {
                final byte[] bytes;
                if ("starter".equals(link.getHost()) && STARTERS.contains(link.getPath())) {
                    try (InputStream stream = getAssets().open("cases" + link.getPath() + ".waffle-case.json")) {
                        bytes = readBounded(stream);
                    }
                } else {
                    final String path = link.getEncodedPath();
                    if (!"case".equals(link.getHost()) || (path != null && !path.isEmpty() && !"/".equals(path)) ||
                            !link.getQueryParameterNames().equals(Set.of("src")) ||
                            link.getQueryParameters("src").size() != 1) {
                        throw new IOException("Invalid case link.");
                    }
                    bytes = fetch(link.getQueryParameter("src"));
                }
                runOnUiThread(() -> deliver(id, bytes, null, fromLink));
            } catch (Exception error) {
                final String message = error.getMessage();
                runOnUiThread(() -> deliver(id, null, message == null ? "Could not read case." : message, fromLink));
            }
        });
    }

    private void deliver(int id, byte[] bytes, String error, boolean fromLink) {
        if (id != sequence || isFinishing() || isDestroyed()) return;
        try {
            caseReady(bytes, error, fromLink);
        } catch (UnsatisfiedLinkError failure) {
            Log.e("WaffleCase", "Could not connect to the native case reader.", failure);
        }
    }

    private static boolean privateIpv4(String host) {
        if (host == null || !host.matches("(0|[1-9][0-9]{0,2})(\\.(0|[1-9][0-9]{0,2})){3}")) return false;
        final String[] parts = host.split("\\.");
        for (String part : parts) if (Integer.parseInt(part) > 255) return false;
        final int first = Integer.parseInt(parts[0]);
        final int second = Integer.parseInt(parts[1]);
        return first == 10 || (first == 172 && second >= 16 && second <= 31) || (first == 192 && second == 168);
    }

    private static byte[] fetch(String source) throws IOException {
        final URI uri;
        try {
            uri = URI.create(source);
        } catch (IllegalArgumentException failure) {
            throw new IOException("Invalid case address.");
        }
        final String path = uri.getRawPath();
        if (!"http".equals(uri.getScheme()) || !privateIpv4(uri.getHost()) || uri.getPort() < 1024 ||
                uri.getPort() > 65535 || !(uri.getHost() + ":" + uri.getPort()).equals(uri.getRawAuthority()) ||
                uri.getRawQuery() != null || uri.getRawFragment() != null ||
                path == null || !path.matches("/cases/[a-zA-Z0-9_-][a-zA-Z0-9_.-]{0,100}\\.waffle-case\\.json")) {
            throw new IOException("Use a case link from the private LAN install page.");
        }
        final HttpURLConnection connection = (HttpURLConnection) uri.toURL().openConnection(Proxy.NO_PROXY);
        connection.setInstanceFollowRedirects(false);
        connection.setConnectTimeout(4000);
        connection.setReadTimeout(4000);
        connection.setRequestProperty("Accept", MIME);
        try {
            if (connection.getResponseCode() != HttpURLConnection.HTTP_OK || !MIME.equals(connection.getContentType())) {
                throw new IOException("The LAN install page could not supply this case.");
            }
            if (connection.getContentLengthLong() > MAX_BYTES) throw new IOException("Case exceeds the 8 MiB size limit.");
            try (InputStream stream = connection.getInputStream()) {
                return readBounded(stream);
            }
        } finally {
            connection.disconnect();
        }
    }

    private static byte[] readBounded(InputStream stream) throws IOException {
        final long deadline = System.nanoTime() + 12_000_000_000L;
        final ByteArrayOutputStream bytes = new ByteArrayOutputStream();
        final byte[] chunk = new byte[16384];
        int count;
        while ((count = stream.read(chunk)) != -1) {
            if (Thread.currentThread().isInterrupted() || System.nanoTime() > deadline) {
                throw new IOException("Case download expired.");
            }
            if (count > MAX_BYTES - bytes.size()) throw new IOException("Case exceeds the 8 MiB size limit.");
            bytes.write(chunk, 0, count);
        }
        return bytes.toByteArray();
    }
}
