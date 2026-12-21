package lpsh.nativeclient.assets;

import java.io.ByteArrayInputStream;
import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.nio.charset.Charset;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.Collections;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;

public final class LegacyAssets {
    private static final Charset CP932 = Charset.forName("windows-31j");
    private final Map<String, byte[]> top;
    private final Map<String, byte[]> sounds;
    private final Map<String, Map<String, byte[]>> archives = new LinkedHashMap<>();

    private LegacyAssets(Map<String, byte[]> top, Map<String, byte[]> sounds) {
        this.top = top;
        this.sounds = sounds;
    }

    public static LegacyAssets loadBundled() throws IOException {
        try (InputStream input = LegacyAssets.class.getResourceAsStream("/game/Lost_Planet.assets.jar")) {
            if (input == null) {
                throw new IOException("Bundled Lost_Planet.assets.jar is missing");
            }
            Map<String, byte[]> top = readZip(input.readAllBytes(), StandardCharsets.UTF_8);
            byte[] soundJar = top.get("sound.jar");
            if (soundJar == null) {
                throw new IOException("sound.jar is missing from the game assets");
            }
            return new LegacyAssets(top, readZip(soundJar, CP932));
        }
    }

    public byte[] topLevel(String name) {
        byte[] value = top.get(name);
        return value == null ? null : value.clone();
    }

    public byte[] sound(String name) {
        byte[] value = sounds.get(name);
        return value == null ? null : value.clone();
    }

    public List<String> mldNames() {
        List<String> result = new ArrayList<>();
        for (String name : sounds.keySet()) {
            if (name.toLowerCase(java.util.Locale.ROOT).endsWith(".mld")) {
                result.add(name);
            }
        }
        Collections.sort(result);
        return List.copyOf(result);
    }

    public synchronized List<String> archiveNames(String archiveName) throws IOException {
        return List.copyOf(archive(archiveName).keySet());
    }

    public synchronized byte[] asset(String archiveName, String entryName) throws IOException {
        byte[] value = archive(archiveName).get(entryName);
        return value == null ? null : value.clone();
    }

    private Map<String, byte[]> archive(String archiveName) throws IOException {
        Map<String, byte[]> loaded = archives.get(archiveName);
        if (loaded != null) {
            return loaded;
        }
        byte[] bytes = top.get(archiveName);
        if (bytes == null) {
            throw new IOException("Legacy archive is missing: " + archiveName);
        }
        loaded = readZip(bytes, CP932);
        archives.put(archiveName, loaded);
        return loaded;
    }

    private static Map<String, byte[]> readZip(byte[] bytes, Charset charset) throws IOException {
        Map<String, byte[]> result = new LinkedHashMap<>();
        try (ZipInputStream zip = new ZipInputStream(new ByteArrayInputStream(bytes), charset)) {
            ZipEntry entry;
            while ((entry = zip.getNextEntry()) != null) {
                if (!entry.isDirectory()) {
                    ByteArrayOutputStream output = new ByteArrayOutputStream();
                    zip.transferTo(output);
                    result.put(entry.getName(), output.toByteArray());
                }
                zip.closeEntry();
            }
        }
        return result;
    }
}
