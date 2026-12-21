package lpsh.nativeclient.assets;

import org.junit.jupiter.api.Test;

import java.util.List;

import static org.junit.jupiter.api.Assertions.assertNotNull;
import static org.junit.jupiter.api.Assertions.assertTrue;

class LegacyAssetsTest {
    @Test
    void opensCp932NestedArchivesAndDecodesMagentaTransparency() throws Exception {
        LegacyAssets assets = LegacyAssets.loadBundled();
        List<String> names = assets.archiveNames("effect.jar");
        String bitmap = names.stream()
                .filter(name -> name.toLowerCase(java.util.Locale.ROOT).endsWith(".bmp"))
                .findFirst()
                .orElseThrow();
        byte[] encoded = assets.asset("effect.jar", bitmap);
        assertNotNull(encoded);
        RgbaImage image = new LegacyImageDecoder().decode(encoded, true);
        assertTrue(image.width() > 0);
        assertTrue(image.height() > 0);
        assertTrue(java.util.Arrays.stream(image.pixels())
                .anyMatch(pixel -> (pixel >>> 24) == 0), "expected keyed transparent pixels");
    }
}
