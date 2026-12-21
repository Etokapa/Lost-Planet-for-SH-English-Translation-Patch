package lpsh.nativeclient.mods;

import lpsh.nativeclient.platform.DiagnosticLog;
import org.junit.jupiter.api.Test;
import org.junit.jupiter.api.io.TempDir;

import javax.imageio.ImageIO;
import java.awt.image.BufferedImage;
import java.io.ByteArrayInputStream;
import java.io.ByteArrayOutputStream;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;
import java.util.zip.ZipOutputStream;

import static org.junit.jupiter.api.Assertions.assertArrayEquals;
import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertTrue;

class TexturePackManagerTest {
    @TempDir
    Path temporary;

    @Test
    void replacesNestedTextureAndPreservesOtherEntries() throws Exception {
        byte[] originalTexture = png(solid(2, 1, 0xff203040));
        byte[] replacementTexture = png(solid(4, 2, 0xff405060));
        byte[] nested = zip(Map.of("effect1.bmp", originalTexture, "keep.bin", new byte[]{9}));
        Path game = temporary.resolve("game.jar");
        Files.write(game, zip(Map.of("effect.jar", nested, "game.class", new byte[]{7})));
        Path pack = temporary.resolve("packs").resolve("hd");
        Files.createDirectories(pack);
        Files.write(pack.resolve("effect1.png"), replacementTexture);
        Files.writeString(pack.resolve("manifest.json"), """
                {
                  "id": "hd",
                  "name": "HD Test",
                  "version": "1",
                  "replacements": [
                    {"target": "effect.jar!/effect1.bmp", "source": "effect1.png"}
                  ]
                }
                """);

        TexturePackManager.apply(game, List.of("hd"), new DiagnosticLog(false),
                temporary.resolve("packs"));

        Map<String, byte[]> outer = unzip(Files.readAllBytes(game));
        Map<String, byte[]> inner = unzip(outer.get("effect.jar"));
        BufferedImage decoded = ImageIO.read(new ByteArrayInputStream(inner.get("effect1.bmp")));
        assertEquals(4, decoded.getWidth());
        assertEquals(2, decoded.getHeight());
        String dimensions = new String(outer.get(
                "META-INF/lpsh-texture-dimensions.properties"));
        assertTrue(dimensions.contains("=2x1"));
        assertArrayEquals(new byte[]{9}, inner.get("keep.bin"));
        assertArrayEquals(new byte[]{7}, outer.get("game.class"));
        assertEquals(1, TexturePackManager.discover(temporary.resolve("packs")).size());
    }

    @Test
    void acceptsHandEditedManifestCorrectsExtensionAndPreservesTransparency() throws Exception {
        BufferedImage original = new BufferedImage(2, 1, BufferedImage.TYPE_INT_ARGB);
        original.setRGB(0, 0, 0x00ff00ff);
        original.setRGB(1, 0, 0xff204060);
        byte[] nested = zip(Map.of("lp_00.gif", png(original)));
        Path game = temporary.resolve("game.jar");
        Files.write(game, zip(Map.of("conpane.jar", nested)));

        BufferedImage replacement = new BufferedImage(4, 2, BufferedImage.TYPE_INT_RGB);
        for (int y = 0; y < replacement.getHeight(); y++) {
            for (int x = 0; x < replacement.getWidth(); x++) {
                replacement.setRGB(x, y, 0xffc08040);
            }
        }
        Path pack = temporary.resolve("packs").resolve("HD");
        Files.createDirectories(pack);
        Files.write(pack.resolve("lp_00.png"), png(replacement));
        Files.writeString(pack.resolve("manifest.json"), """
                {
                  "id": "HD",
                  "replacements": [
                    {
                      "target": "conpane.jar!/lp_00.bmp",
                      "source": "lp_00.png",
                    }
                  ]
                }
                """);

        assertEquals(1, TexturePackManager.discover(temporary.resolve("packs")).size());
        TexturePackManager.apply(game, List.of("HD"), new DiagnosticLog(false),
                temporary.resolve("packs"));

        byte[] replaced = unzip(unzip(Files.readAllBytes(game))
                .get("conpane.jar")).get("lp_00.gif");
        BufferedImage decoded = ImageIO.read(new ByteArrayInputStream(replaced));
        assertEquals(0, decoded.getRGB(0, 0) >>> 24);
        assertEquals(255, decoded.getRGB(3, 0) >>> 24);
    }

    private static byte[] zip(Map<String, byte[]> values) throws Exception {
        ByteArrayOutputStream output = new ByteArrayOutputStream();
        try (ZipOutputStream zip = new ZipOutputStream(output)) {
            for (Map.Entry<String, byte[]> entry : values.entrySet()) {
                zip.putNextEntry(new ZipEntry(entry.getKey()));
                zip.write(entry.getValue());
                zip.closeEntry();
            }
        }
        return output.toByteArray();
    }

    private static byte[] png(BufferedImage image) throws Exception {
        ByteArrayOutputStream output = new ByteArrayOutputStream();
        ImageIO.write(image, "png", output);
        return output.toByteArray();
    }

    private static BufferedImage solid(int width, int height, int argb) {
        BufferedImage image = new BufferedImage(width, height, BufferedImage.TYPE_INT_ARGB);
        for (int y = 0; y < height; y++) {
            for (int x = 0; x < width; x++) {
                image.setRGB(x, y, argb);
            }
        }
        return image;
    }

    private static Map<String, byte[]> unzip(byte[] source) throws Exception {
        Map<String, byte[]> values = new LinkedHashMap<>();
        try (ZipInputStream zip = new ZipInputStream(new ByteArrayInputStream(source))) {
            ZipEntry entry;
            while ((entry = zip.getNextEntry()) != null) {
                values.put(entry.getName(), zip.readAllBytes());
            }
        }
        return values;
    }
}
