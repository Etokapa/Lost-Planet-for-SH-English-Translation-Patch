package opendoja.g3d;

import java.io.IOException;
import java.io.InputStream;
import java.security.MessageDigest;
import java.security.NoSuchAlgorithmException;
import java.util.Properties;
import java.util.concurrent.ConcurrentHashMap;

/**
 * Retains the coordinate-space size of an original texture when a native
 * texture pack substitutes storage with a differently sized image.
 */
public final class TextureDimensionRegistry {
    public static final String RESOURCE = "META-INF/lpsh-texture-dimensions.properties";
    private static final ConcurrentHashMap<String, Dimensions> DIMENSIONS = new ConcurrentHashMap<>();
    private static volatile boolean resourcesLoaded;

    private TextureDimensionRegistry() {
    }

    public static void register(byte[] replacement, int logicalWidth, int logicalHeight) {
        if (replacement != null && logicalWidth > 0 && logicalHeight > 0) {
            DIMENSIONS.put(sha256(replacement), new Dimensions(logicalWidth, logicalHeight));
        }
    }

    static Dimensions resolve(byte[] image, int storageWidth, int storageHeight) {
        loadResources();
        return DIMENSIONS.getOrDefault(sha256(image),
                new Dimensions(storageWidth, storageHeight));
    }

    public static String digest(byte[] image) {
        return sha256(image);
    }

    private static void loadResources() {
        if (resourcesLoaded) {
            return;
        }
        synchronized (DIMENSIONS) {
            if (resourcesLoaded) {
                return;
            }
            ClassLoader loader = Thread.currentThread().getContextClassLoader();
            if (loader == null) {
                loader = TextureDimensionRegistry.class.getClassLoader();
            }
            try {
                var resources = loader.getResources(RESOURCE);
                while (resources.hasMoreElements()) {
                    Properties values = new Properties();
                    try (InputStream input = resources.nextElement().openStream()) {
                        values.load(input);
                    }
                    for (String digest : values.stringPropertyNames()) {
                        String[] size = values.getProperty(digest, "").split("x", 2);
                        if (size.length == 2) {
                            int width = Integer.parseInt(size[0]);
                            int height = Integer.parseInt(size[1]);
                            if (width > 0 && height > 0) {
                                DIMENSIONS.putIfAbsent(digest, new Dimensions(width, height));
                            }
                        }
                    }
                }
            } catch (IOException | NumberFormatException ignored) {
                // Runtime registration still covers normal native-pack staging.
            }
            resourcesLoaded = true;
        }
    }

    private static String sha256(byte[] data) {
        if (data == null) {
            return "";
        }
        try {
            byte[] digest = MessageDigest.getInstance("SHA-256").digest(data);
            StringBuilder result = new StringBuilder(digest.length * 2);
            for (byte value : digest) {
                result.append(Character.forDigit((value >>> 4) & 15, 16));
                result.append(Character.forDigit(value & 15, 16));
            }
            return result.toString();
        } catch (NoSuchAlgorithmException exception) {
            throw new IllegalStateException(exception);
        }
    }

    record Dimensions(int width, int height) {
    }
}
