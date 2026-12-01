package org.waffle.nativedemo;

import java.io.File;
import java.io.FileInputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.RandomAccessFile;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.Iterator;
import java.util.List;
import java.util.Map;
import org.json.JSONArray;
import org.json.JSONObject;

/**
 * Finds the pieces of a published APK recipe (native/tools/apk-recipe.mjs) on
 * this phone: zip entries of installed APKs, matched by CRC-32 and size, and
 * overlay files, matched by SHA-256. The caller checks each piece's SHA-256, so
 * a false match only costs a download.
 */
final class DevApks {
    private static final class Range {
        final File file;
        final long offset;

        Range(File file, long offset) {
            this.file = file;
            this.offset = offset;
        }
    }

    private final Map<String, List<Range>> entries = new HashMap<>();
    private final Map<String, File> files = new HashMap<>();

    /** Indexes every entry of a local APK. Unreadable or odd files are skipped. */
    void addApk(String path) {
        if (path == null) return;
        File apk = new File(path);
        try (RandomAccessFile in = new RandomAccessFile(apk, "r")) {
            long length = in.length();
            int tail = (int) Math.min(length, 22 + 65535);
            ByteBuffer end = read(in, length - tail, tail);
            int at = -1;
            for (int i = tail - 22; i >= 0; i--) {
                if (end.getInt(i) == 0x06054b50) { at = i; break; }
            }
            if (at < 0) return;
            int count = end.getShort(at + 10) & 0xffff;
            long directorySize = end.getInt(at + 12) & 0xffffffffL;
            long directoryStart = end.getInt(at + 16) & 0xffffffffL;
            ByteBuffer directory = read(in, directoryStart, (int) directorySize);
            int p = 0;
            for (int i = 0; i < count; i++) {
                if (directory.getInt(p) != 0x02014b50) return;
                long crc = directory.getInt(p + 16) & 0xffffffffL;
                long size = directory.getInt(p + 20) & 0xffffffffL;
                int nameLength = directory.getShort(p + 28) & 0xffff;
                int extraLength = directory.getShort(p + 30) & 0xffff;
                int commentLength = directory.getShort(p + 32) & 0xffff;
                long local = directory.getInt(p + 42) & 0xffffffffL;
                ByteBuffer header = read(in, local, 30);
                if (header.getInt(0) == 0x04034b50) {
                    long start = local + 30 + (header.getShort(26) & 0xffff) + (header.getShort(28) & 0xffff);
                    entries.computeIfAbsent(crc + ":" + size, key -> new ArrayList<>()).add(new Range(apk, start));
                }
                p += 46 + nameLength + extraLength + commentLength;
            }
        } catch (IOException | RuntimeException e) {
            // Another app's APK may be unreadable; its pieces are downloaded instead.
        }
    }

    /** A local file whose whole content has this SHA-256 (overlay files). */
    void addFile(String sha, File file) {
        if (file.isFile()) files.put(sha, file);
    }

    /** Candidate bytes for a part [sha, size, crc32], each still to be checked. */
    List<byte[]> candidates(JSONArray part) {
        List<byte[]> found = new ArrayList<>();
        String sha = part.optString(0);
        long size = part.optLong(1);
        File file = files.get(sha);
        if (file != null && file.length() == size) {
            try (InputStream in = new FileInputStream(file)) {
                byte[] bytes = new byte[(int) size];
                int done = 0;
                for (int read; done < bytes.length && (read = in.read(bytes, done, bytes.length - done)) > 0; ) done += read;
                if (done == bytes.length) found.add(bytes);
            } catch (IOException ignored) {
                // Fall through to the APKs.
            }
        }
        List<Range> ranges = entries.get(part.optLong(2) + ":" + size);
        if (ranges != null) for (Range range : ranges) {
            try (RandomAccessFile in = new RandomAccessFile(range.file, "r")) {
                found.add(read(in, range.offset, (int) size).array());
            } catch (IOException ignored) {
                // Try the next copy.
            }
        }
        return found;
    }

    /** True when some local copy might hold this part (for download estimates). */
    boolean mayHave(JSONArray part) {
        File file = files.get(part.optString(0));
        return (file != null && file.length() == part.optLong(1)) || entries.containsKey(part.optLong(2) + ":" + part.optLong(1));
    }

    /** Overlay files from the deploy record's ui and art lanes. */
    void addOverlay(File overlay, JSONObject record) {
        JSONObject lanes = record.optJSONObject("lanes");
        if (lanes == null) return;
        for (String lane : new String[]{"ui", "art"}) {
            JSONObject entry = lanes.optJSONObject(lane);
            JSONObject listed = entry == null ? null : entry.optJSONObject("files");
            if (listed == null) continue;
            for (Iterator<String> it = listed.keys(); it.hasNext(); ) {
                String path = it.next();
                addFile(listed.optString(path), new File(overlay, path));
            }
        }
    }

    private static ByteBuffer read(RandomAccessFile in, long offset, int length) throws IOException {
        byte[] bytes = new byte[length];
        in.seek(offset);
        in.readFully(bytes);
        return ByteBuffer.wrap(bytes).order(ByteOrder.LITTLE_ENDIAN);
    }
}
