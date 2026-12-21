package lpsh.nativeclient.mods;

import com.google.gson.Gson;
import com.google.gson.Strictness;
import com.google.gson.stream.JsonReader;
import lpsh.nativeclient.platform.DiagnosticLog;
import lpsh.nativeclient.platform.NativeConfig;
import opendoja.g3d.TextureDimensionRegistry;

import javax.imageio.ImageIO;
import javax.imageio.ImageReader;
import javax.imageio.stream.ImageInputStream;
import java.awt.image.BufferedImage;
import java.io.ByteArrayInputStream;
import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.io.StringReader;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.StandardCopyOption;
import java.security.MessageDigest;
import java.security.NoSuchAlgorithmException;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Enumeration;
import java.util.Iterator;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Locale;
import java.util.Map;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;
import java.util.zip.ZipOutputStream;

public final class TexturePackManager {
    private static final Gson JSON = new Gson();
    private static final int MAX_TEXTURE_DIMENSION = 32_768;
    private static final long MAX_TEXTURE_PIXELS = 268_435_456L;

    private TexturePackManager() {
    }

    public static void main(String[] args) {
        discover().forEach(pack -> System.out.println(pack.id() + "\t" + pack.name()
                + "\t" + pack.replacementCount()));
    }

    public static Path root() {
        return NativeConfig.path().getParent().resolve("texture-packs");
    }

    public static List<TexturePack> discover() {
        return discover(root());
    }

    static List<TexturePack> discover(Path root) {
        List<TexturePack> result = new ArrayList<>();
        if (!Files.isDirectory(root)) {
            return result;
        }
        try (var directories = Files.list(root)) {
            directories.filter(Files::isDirectory).sorted().forEach(directory -> {
                Path manifestPath = directory.resolve("manifest.json");
                if (!Files.isRegularFile(manifestPath)) {
                    return;
                }
                try {
                    Manifest manifest = readManifest(manifestPath);
                    if (manifest != null && safeID(manifest.id)) {
                        result.add(new TexturePack(manifest.id,
                                text(manifest.name, manifest.id),
                                text(manifest.version, "unspecified"),
                                directory, manifest.replacements == null ? 0 : manifest.replacements.size()));
                    }
                } catch (Exception ignored) {
                }
            });
        } catch (IOException ignored) {
        }
        return List.copyOf(result);
    }

    public static void apply(Path gameJar, List<String> enabledPacks, DiagnosticLog log) throws IOException {
        apply(gameJar, enabledPacks, log, root());
    }

    static void apply(Path gameJar, List<String> enabledPacks, DiagnosticLog log,
                      Path texturePackRoot) throws IOException {
        if (enabledPacks == null || enabledPacks.isEmpty()) {
            return;
        }
        Map<String, TexturePack> installed = new LinkedHashMap<>();
        discover(texturePackRoot).forEach(pack -> installed.put(pack.id(), pack));
        byte[] archive = Files.readAllBytes(gameJar);
        byte[] originalArchive = archive;
        Map<String, String> dimensionMetadata = new LinkedHashMap<>();
        int replacements = 0;
        for (String enabled : enabledPacks) {
            TexturePack pack = installed.get(enabled);
            if (pack == null) {
                log.write("Texture pack not found; skipped id=" + enabled);
                continue;
            }
            Manifest manifest;
            try {
                manifest = readManifest(pack.directory().resolve("manifest.json"));
            } catch (Exception exception) {
                log.write("Texture pack manifest is invalid; skipped id=" + enabled
                        + " reason=" + exception.getMessage());
                continue;
            }
            if (manifest.replacements == null) {
                continue;
            }
            for (Replacement replacement : manifest.replacements) {
                try {
                    String[] requestedTarget = targetPath(replacement.target);
                    String[] target = resolveTargetPath(originalArchive, requestedTarget);
                    if (!Arrays.equals(requestedTarget, target)) {
                        log.write("Texture target extension corrected "
                                + String.join("!/", requestedTarget) + " -> "
                                + String.join("!/", target));
                    }
                    Path source = safeSource(pack.directory(), replacement.source);
                    byte[] existing = readNestedEntry(archive, target, 0);
                    byte[] original = readNestedEntry(originalArchive, target, 0);
                    if (existing == null) {
                        log.write("Texture target does not exist; original retained target=" + replacement.target);
                        continue;
                    }
                    if (replacement.originalSha256 != null
                            && !replacement.originalSha256.isBlank()
                            && (original == null
                            || !sha256(original).equalsIgnoreCase(replacement.originalSha256.trim()))) {
                        log.write("Texture target hash mismatch; original retained target=" + replacement.target);
                        continue;
                    }
                    BufferedImage originalImage = decodeImage(original, "original");
                    byte[] replacementBytes = preserveOriginalTransparency(
                            originalImage, Files.readAllBytes(source));
                    BufferedImage replacementImage = decodeImage(replacementBytes, "replacement");
                    TextureDimensionRegistry.register(replacementBytes,
                            originalImage.getWidth(), originalImage.getHeight());
                    dimensionMetadata.put(TextureDimensionRegistry.digest(replacementBytes),
                            originalImage.getWidth() + "x" + originalImage.getHeight());
                    archive = replaceNestedEntry(archive, target, 0, replacementBytes);
                    log.write("Texture replacement staged target=" + replacement.target
                            + " logical=" + originalImage.getWidth() + "x" + originalImage.getHeight()
                            + " storage=" + replacementImage.getWidth() + "x"
                            + replacementImage.getHeight());
                    replacements++;
                } catch (Exception exception) {
                    log.write("Texture replacement rejected pack=" + enabled + " target="
                            + replacement.target + " reason=" + exception.getMessage());
                }
            }
        }
        if (replacements > 0) {
            archive = addDimensionMetadata(archive, dimensionMetadata);
            Path temporary = gameJar.resolveSibling(gameJar.getFileName() + ".textures.tmp");
            Files.write(temporary, archive);
            Files.move(temporary, gameJar, StandardCopyOption.REPLACE_EXISTING);
        }
        log.write("Texture packs applied enabled=" + enabledPacks.size() + " replacements=" + replacements);
    }

    private static Manifest readManifest(Path path) throws IOException {
        String source = removeTrailingCommas(Files.readString(path, StandardCharsets.UTF_8));
        try (JsonReader reader = new JsonReader(new StringReader(source))) {
            // Texture packs are hand-edited. Permit comments and trailing commas.
            reader.setStrictness(Strictness.LENIENT);
            return JSON.fromJson(reader, Manifest.class);
        }
    }

    private static String removeTrailingCommas(String source) {
        StringBuilder result = new StringBuilder(source.length());
        boolean quoted = false;
        boolean escaped = false;
        for (int index = 0; index < source.length(); index++) {
            char character = source.charAt(index);
            if (quoted) {
                result.append(character);
                if (escaped) {
                    escaped = false;
                } else if (character == '\\') {
                    escaped = true;
                } else if (character == '"') {
                    quoted = false;
                }
                continue;
            }
            if (character == '"') {
                quoted = true;
                result.append(character);
                continue;
            }
            if (character == ',') {
                int lookahead = index + 1;
                while (lookahead < source.length()
                        && Character.isWhitespace(source.charAt(lookahead))) {
                    lookahead++;
                }
                if (lookahead < source.length()
                        && (source.charAt(lookahead) == '}' || source.charAt(lookahead) == ']')) {
                    continue;
                }
            }
            result.append(character);
        }
        return result.toString();
    }

    private static String[] targetPath(String target) {
        if (target == null || target.isBlank()) {
            throw new IllegalArgumentException("empty target");
        }
        String[] parts = Arrays.stream(target.replace('\\', '/').split("!/"))
                .map(String::trim).toArray(String[]::new);
        for (String part : parts) {
            if (part.isEmpty() || part.startsWith("/") || part.contains("../") || part.equals("..")) {
                throw new IllegalArgumentException("unsafe target");
            }
        }
        String asset = parts[parts.length - 1].toLowerCase(Locale.ROOT);
        if (!(asset.endsWith(".bmp") || asset.endsWith(".png") || asset.endsWith(".gif")
                || asset.endsWith(".jpg") || asset.endsWith(".jpeg"))) {
            throw new IllegalArgumentException("target is not a supported texture");
        }
        return parts;
    }

    private static String[] resolveTargetPath(byte[] archive, String[] requested) throws IOException {
        String[] resolved = Arrays.copyOf(requested, requested.length);
        byte[] current = archive;
        for (int depth = 0; depth < resolved.length; depth++) {
            Map<String, byte[]> entries = readEntries(current);
            if (!entries.containsKey(resolved[depth]) && depth == resolved.length - 1) {
                String expected = resolved[depth].replace('\\', '/');
                int slash = expected.lastIndexOf('/');
                int dot = expected.lastIndexOf('.');
                String prefix = dot > slash ? expected.substring(0, dot) : expected;
                List<String> matches = entries.keySet().stream()
                        .filter(name -> imageExtension(name)
                                && stripImageExtension(name).equalsIgnoreCase(prefix))
                        .toList();
                if (matches.size() == 1) {
                    resolved[depth] = matches.getFirst();
                }
            }
            byte[] entry = entries.get(resolved[depth]);
            if (entry == null || depth == resolved.length - 1) {
                break;
            }
            current = entry;
        }
        return resolved;
    }

    private static boolean imageExtension(String name) {
        String lower = name.toLowerCase(Locale.ROOT);
        return lower.endsWith(".bmp") || lower.endsWith(".png") || lower.endsWith(".gif")
                || lower.endsWith(".jpg") || lower.endsWith(".jpeg");
    }

    private static String stripImageExtension(String name) {
        int dot = name.lastIndexOf('.');
        return dot < 0 ? name : name.substring(0, dot);
    }

    private static byte[] preserveOriginalTransparency(BufferedImage originalImage, byte[] replacement)
            throws IOException {
        BufferedImage replacementImage = decodeImage(replacement, "replacement");
        if (!hasTransparentPixels(originalImage)
                || hasTransparentPixels(replacementImage)) {
            return replacement;
        }
        int width = replacementImage.getWidth();
        int height = replacementImage.getHeight();
        BufferedImage result = new BufferedImage(width, height, BufferedImage.TYPE_INT_ARGB);
        for (int y = 0; y < height; y++) {
            int sourceY = Math.min(originalImage.getHeight() - 1,
                    y * originalImage.getHeight() / height);
            for (int x = 0; x < width; x++) {
                int sourceX = Math.min(originalImage.getWidth() - 1,
                        x * originalImage.getWidth() / width);
                int color = replacementImage.getRGB(x, y);
                if ((originalImage.getRGB(sourceX, sourceY) >>> 24) == 0) {
                    color &= 0x00ffffff;
                }
                result.setRGB(x, y, color);
            }
        }
        ByteArrayOutputStream encoded = new ByteArrayOutputStream();
        if (!ImageIO.write(result, "png", encoded)) {
            throw new IOException("PNG encoder unavailable");
        }
        return encoded.toByteArray();
    }

    private static BufferedImage decodeImage(byte[] data, String role) throws IOException {
        if (data == null || data.length == 0) {
            throw new IOException(role + " image is empty");
        }
        try (ImageInputStream input = ImageIO.createImageInputStream(
                new ByteArrayInputStream(data))) {
            if (input == null) {
                throw new IOException(role + " image cannot be read");
            }
            Iterator<ImageReader> readers = ImageIO.getImageReaders(input);
            if (!readers.hasNext()) {
                throw new IOException(role + " image format is unsupported or corrupt");
            }
            ImageReader reader = readers.next();
            try {
                reader.setInput(input, true, true);
                int width = reader.getWidth(0);
                int height = reader.getHeight(0);
                if (width <= 0 || height <= 0) {
                    throw new IOException(role + " image has zero size");
                }
                if (width > MAX_TEXTURE_DIMENSION || height > MAX_TEXTURE_DIMENSION
                        || (long) width * height > MAX_TEXTURE_PIXELS) {
                    throw new IOException(role + " image is oversized: "
                            + width + "x" + height);
                }
                BufferedImage image = reader.read(0);
                if (image == null) {
                    throw new IOException(role + " image could not be decoded");
                }
                return image;
            } finally {
                reader.dispose();
            }
        }
    }

    private static byte[] addDimensionMetadata(byte[] archive,
                                               Map<String, String> metadata) throws IOException {
        Map<String, byte[]> entries = readEntries(archive);
        StringBuilder content = new StringBuilder();
        metadata.entrySet().stream().sorted(Map.Entry.comparingByKey()).forEach(entry ->
                content.append(entry.getKey()).append('=').append(entry.getValue()).append('\n'));
        entries.put(TextureDimensionRegistry.RESOURCE,
                content.toString().getBytes(StandardCharsets.US_ASCII));
        return writeEntries(entries);
    }

    private static boolean hasTransparentPixels(BufferedImage image) {
        if (!image.getColorModel().hasAlpha()) {
            return false;
        }
        for (int y = 0; y < image.getHeight(); y++) {
            for (int x = 0; x < image.getWidth(); x++) {
                if ((image.getRGB(x, y) >>> 24) < 255) {
                    return true;
                }
            }
        }
        return false;
    }

    private static Path safeSource(Path pack, String source) throws IOException {
        if (source == null || source.isBlank()) {
            throw new IOException("empty source");
        }
        Path root = pack.toAbsolutePath().normalize();
        Path candidate = root.resolve(source).normalize();
        if (!candidate.startsWith(root) || !Files.isRegularFile(candidate)) {
            throw new IOException("unsafe or missing source");
        }
        return candidate;
    }

    private static byte[] readNestedEntry(byte[] archive, String[] target, int depth) throws IOException {
        byte[] entry = readEntry(archive, target[depth]);
        if (entry == null || depth == target.length - 1) {
            return entry;
        }
        return readNestedEntry(entry, target, depth + 1);
    }

    private static byte[] replaceNestedEntry(byte[] archive, String[] target, int depth,
                                             byte[] replacement) throws IOException {
        Map<String, byte[]> entries = readEntries(archive);
        byte[] existing = entries.get(target[depth]);
        if (existing == null) {
            throw new IOException("target entry is missing");
        }
        entries.put(target[depth], depth == target.length - 1
                ? replacement : replaceNestedEntry(existing, target, depth + 1, replacement));
        return writeEntries(entries);
    }

    private static byte[] readEntry(byte[] archive, String name) throws IOException {
        try (ZipInputStream jar = new ZipInputStream(new ByteArrayInputStream(archive))) {
            ZipEntry entry;
            while ((entry = jar.getNextEntry()) != null) {
                if (name.equals(entry.getName())) {
                    return jar.readAllBytes();
                }
            }
        }
        return null;
    }

    private static Map<String, byte[]> readEntries(byte[] archive) throws IOException {
        Map<String, byte[]> entries = new LinkedHashMap<>();
        try (ZipInputStream jar = new ZipInputStream(new ByteArrayInputStream(archive))) {
            ZipEntry entry;
            while ((entry = jar.getNextEntry()) != null) {
                entries.put(entry.getName(), entry.isDirectory() ? new byte[0] : jar.readAllBytes());
            }
        }
        return entries;
    }

    private static byte[] writeEntries(Map<String, byte[]> entries) throws IOException {
        ByteArrayOutputStream bytes = new ByteArrayOutputStream();
        try (ZipOutputStream jar = new ZipOutputStream(bytes)) {
            for (Map.Entry<String, byte[]> item : entries.entrySet()) {
                ZipEntry entry = new ZipEntry(item.getKey());
                jar.putNextEntry(entry);
                if (!entry.isDirectory()) {
                    jar.write(item.getValue());
                }
                jar.closeEntry();
            }
        }
        return bytes.toByteArray();
    }

    private static String sha256(byte[] data) {
        try {
            byte[] digest = MessageDigest.getInstance("SHA-256").digest(data);
            StringBuilder text = new StringBuilder(digest.length * 2);
            for (byte value : digest) {
                text.append(String.format(Locale.ROOT, "%02x", value));
            }
            return text.toString();
        } catch (NoSuchAlgorithmException exception) {
            throw new IllegalStateException(exception);
        }
    }

    private static boolean safeID(String value) {
        return value != null && value.matches("[A-Za-z0-9._-]{1,64}");
    }

    private static String text(String value, String fallback) {
        return value == null || value.isBlank() ? fallback : value.trim();
    }

    public record TexturePack(String id, String name, String version, Path directory,
                              int replacementCount) {
    }

    private static final class Manifest {
        String id;
        String name;
        String version;
        List<Replacement> replacements;
    }

    private static final class Replacement {
        String target;
        String source;
        String originalSha256;
    }
}
