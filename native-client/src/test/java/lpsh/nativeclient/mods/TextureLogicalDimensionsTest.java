package lpsh.nativeclient.mods;

import opendoja.g3d.SoftwareTexture;
import opendoja.g3d.TextureDimensionRegistry;
import org.junit.jupiter.api.Test;

import javax.imageio.ImageIO;
import java.awt.image.BufferedImage;
import java.io.ByteArrayOutputStream;

import static org.junit.jupiter.api.Assertions.assertEquals;

class TextureLogicalDimensionsTest {
    @Test
    void replacementStorageUsesOriginalLogicalUvSpace() throws Exception {
        BufferedImage image = new BufferedImage(4, 1, BufferedImage.TYPE_INT_ARGB);
        image.setRGB(0, 0, 0xff000001);
        image.setRGB(1, 0, 0xff000002);
        image.setRGB(2, 0, 0xff000003);
        image.setRGB(3, 0, 0xff000004);
        ByteArrayOutputStream encoded = new ByteArrayOutputStream();
        ImageIO.write(image, "png", encoded);
        byte[] bytes = encoded.toByteArray();
        TextureDimensionRegistry.register(bytes, 2, 1);

        SoftwareTexture texture = new SoftwareTexture(bytes, true);

        assertEquals(2, texture.logicalWidth());
        assertEquals(4, texture.width());
        assertEquals(0xff000003, texture.sampleColor(1f, 0f));
    }
}
